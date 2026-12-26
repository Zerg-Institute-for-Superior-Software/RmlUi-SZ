#include "LuaDataModel.h"
#include "LuaPlugin.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/DataVariable.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Lua/Event.h>
#include <RmlUi/Lua/Utilities.h>
#include <new>

#define RMLDATAMODEL "RMLDATAMODEL"
#define RMLTABLEPROXY "RMLTABLEPROXY"

namespace Rml {
namespace Lua {

namespace luabind {
#if LUA_VERSION_NUM < 503
static void lua_reverse(lua_State* L, int a, int b)
{
	for (; a < b; ++a, --b)
	{
		lua_pushvalue(L, a);
		lua_pushvalue(L, b);
		lua_replace(L, a);
		lua_replace(L, b);
	}
}
static void lua_rotate(lua_State* L, int idx, int n)
{
	int n_elems = 0;
	idx = lua_absindex(L, idx);
	n_elems = lua_gettop(L) - idx + 1;
	if (n < 0)
	{
		n += n_elems;
	}
	if (n > 0 && n < n_elems)
	{
		luaL_checkstack(L, 2, "not enough stack slots available");
		n = n_elems - n;
		lua_reverse(L, idx, idx + n - 1);
		lua_reverse(L, idx + n, idx + n_elems - 1);
		lua_reverse(L, idx, idx + n_elems - 1);
	}
}
#endif

static int DefaultErrorHandler(lua_State* L)
{
	const char* msg = lua_tostring(L, 1);
	if (msg == nullptr)
	{
		if (luaL_callmeta(L, 1, "__tostring") && lua_type(L, -1) == LUA_TSTRING)
			return 1;
		else
			msg = lua_pushfstring(L, "(error object is a %s value)", luaL_typename(L, 1));
	}
	luaL_traceback(L, L, msg, 1);
	return 1;
}

static lua_CFunction GetActiveErrorHandler()
{
	const Options& options = LuaPlugin::GetOptions();
	return options.error_handler ? options.error_handler : DefaultErrorHandler;
}

static void LogLuaError(lua_State* L, bool custom_handler)
{
	if (const char* msg = lua_tostring(L, -1))
		Log::Message(Log::LT_WARNING, "%s", msg);
	else if (!custom_handler)
		Log::Message(Log::LT_WARNING, "(non-string Lua error object)");
}

using call_t = Rml::Function<void(void)>;

static int function_call(lua_State* L)
{
	call_t& f = *(call_t*)lua_touserdata(L, 1);
	f();
	return 0;
}

static bool invoke(lua_State* L, call_t f, int argn = 0)
{
	if (!lua_checkstack(L, 4))
	{
		Log::Message(Log::LT_WARNING, "Lua stack overflow in data model callback.");
		lua_pop(L, argn);
		return false;
	}
	const bool custom_handler = (LuaPlugin::GetOptions().error_handler != nullptr);
	lua_pushcfunction(L, GetActiveErrorHandler());
	lua_pushcfunction(L, function_call);
	lua_pushlightuserdata(L, &f);
	lua_rotate(L, -argn - 3, 3);
	if (lua_pcall(L, 1 + argn, 0, lua_gettop(L) - argn - 2) != LUA_OK)
	{
		LogLuaError(L, custom_handler);
		lua_pop(L, 2);
		return false;
	}
	lua_pop(L, 1);
	return true;
}

static bool invoke_transform(lua_State* L, int func_idx, const VariantList& arguments, Variant& out_result)
{
	const int nargs = static_cast<int>(arguments.size());
	if (!lua_checkstack(L, nargs + 4))
	{
		Log::Message(Log::LT_WARNING, "Lua stack overflow in data model transform.");
		return false;
	}

	const int top = lua_gettop(L);
	const bool custom_handler = (LuaPlugin::GetOptions().error_handler != nullptr);
	lua_pushcfunction(L, GetActiveErrorHandler());
	const int err_idx = lua_gettop(L);
	lua_pushvalue(L, func_idx);
	for (const Variant& arg : arguments)
		PushVariant(L, &arg);

	if (lua_pcall(L, nargs, 1, err_idx) != LUA_OK)
	{
		LogLuaError(L, custom_handler);
		lua_settop(L, top);
		return false;
	}

	GetVariant(L, -1, &out_result);
	lua_settop(L, top);
	return true;
}

} // namespace luabind

namespace {

static constexpr const char* DATAMODELS_REGISTRY_KEY = "_RMLUI_DATAMODELS";

class LuaLiteralIntDef final : public VariableDefinition {
public:
	LuaLiteralIntDef() : VariableDefinition(DataVariableType::Scalar) {}
	bool Get(void* ptr, Variant& variant) override
	{
		variant = static_cast<int>(reinterpret_cast<intptr_t>(ptr));
		return true;
	}
};

static LuaLiteralIntDef g_lua_literal_int_def;

class LuaObjectDef;

struct LuaDataModelState {
	DataModelConstructor constructor;
	DataModelHandle handle;
	Context* context = nullptr;
	String name;
	lua_State* L = nullptr;
	UniquePtr<LuaObjectDef> object_def;
	int model_ref = LUA_NOREF;
	int valuestore_ref = LUA_NOREF;
	int tablestore_ref = LUA_NOREF;
	int keystore_ref = LUA_NOREF;
	int slotparent_ref = LUA_NOREF;
	int slotkey_ref = LUA_NOREF;
	bool closed = false;

	void Close(lua_State* state_L, bool remove_from_context);
};

struct LuaDataModelUserdata {
	SharedPtr<LuaDataModelState> state;
};

struct TableProxy {
	SharedPtr<LuaDataModelState> state;
	int table_ref = LUA_NOREF;
	int root_key_ref = LUA_NOREF;
};

class LuaObjectDef final : public VariableDefinition {
public:
	explicit LuaObjectDef(LuaDataModelState* state) : VariableDefinition(DataVariableType::Scalar), state(state) {}
	bool Get(void* ptr, Variant& variant) override;
	bool Set(void* ptr, const Variant& variant) override;
	int Size(void* ptr) override;
	DataVariable Child(void* ptr, const DataAddressEntry& address) override;

private:
	LuaDataModelState* state;
};

static TableProxy* ToTableProxy(lua_State* L, int index)
{
	return static_cast<TableProxy*>(luaL_testudata(L, index, RMLTABLEPROXY));
}

static LuaDataModelUserdata* ToDataModelUserdata(lua_State* L, int index)
{
	return static_cast<LuaDataModelUserdata*>(luaL_testudata(L, index, RMLDATAMODEL));
}

static void PushValue(const LuaDataModelState* state, int ref)
{
	lua_State* L = state->L;
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->valuestore_ref);
	lua_rawgeti(L, -1, ref);
	lua_replace(L, -2);
}

static void SetValue(const LuaDataModelState* state, int ref)
{
	// Expects value at top of stack; pops value.
	lua_State* L = state->L;
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->valuestore_ref);
	lua_pushvalue(L, -2);
	lua_rawseti(L, -2, ref);
	lua_pop(L, 2);
}

static void DirtyRootKey(LuaDataModelState* state, int root_key_ref)
{
	if (!state || state->closed || !state->L || root_key_ref == LUA_NOREF || state->keystore_ref == LUA_NOREF)
		return;
	lua_State* L = state->L;
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->keystore_ref);
	lua_rawgeti(L, -1, root_key_ref);
	if (const char* root_key = lua_tostring(L, -1))
		state->handle.DirtyVariable(root_key);
	lua_pop(L, 2);
}

static int LookupChildRef(const LuaDataModelState* state, int container_ref, int key_idx)
{
	lua_State* L = state->L;
	key_idx = lua_absindex(L, key_idx);
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->tablestore_ref);
	lua_rawgeti(L, -1, container_ref);
	lua_replace(L, -2);
	if (lua_type(L, -1) != LUA_TTABLE)
	{
		lua_pop(L, 1);
		return LUA_REFNIL;
	}
	lua_pushvalue(L, key_idx);
	lua_rawget(L, -2);
	int child_ref = LUA_REFNIL;
	if (!lua_isnil(L, -1))
		child_ref = static_cast<int>(lua_tointeger(L, -1));
	lua_pop(L, 2);
	return child_ref;
}

static void EnsureTablestoreEntry(lua_State* L, const LuaDataModelState* state, int container_ref)
{
	// Leaves tablestore[container_ref] table on top of stack.
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->tablestore_ref);
	lua_rawgeti(L, -1, container_ref);
	if (lua_type(L, -1) != LUA_TTABLE)
	{
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_rawseti(L, -3, container_ref);
	}
	lua_replace(L, -2);
}

static void RecordSlotParentKey(lua_State* L, const LuaDataModelState* state, int child_ref, int parent_table_ref, int key_idx)
{
	key_idx = lua_absindex(L, key_idx);
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->slotparent_ref);
	lua_pushinteger(L, parent_table_ref);
	lua_rawseti(L, -2, child_ref);
	lua_pop(L, 1);

	lua_rawgeti(L, LUA_REGISTRYINDEX, state->slotkey_ref);
	lua_pushvalue(L, key_idx);
	lua_rawseti(L, -2, child_ref);
	lua_pop(L, 1);
}

static void ClearSlotParentKey(lua_State* L, const LuaDataModelState* state, int child_ref)
{
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->slotparent_ref);
	lua_pushnil(L);
	lua_rawseti(L, -2, child_ref);
	lua_pop(L, 1);

	lua_rawgeti(L, LUA_REGISTRYINDEX, state->slotkey_ref);
	lua_pushnil(L);
	lua_rawseti(L, -2, child_ref);
	lua_pop(L, 1);
}

static TableProxy* NewTableProxy(const SharedPtr<LuaDataModelState>& state, int root_key_ref);

// Single-source-of-truth lookup/materialization of a child ref for raw_table[key].
// Shared by TableProxyGet, TableProxyNext/Ipairs, and LuaObjectDef::Child.
static int GetOrCreateChildRef(const SharedPtr<LuaDataModelState>& state, int parent_table_ref, int root_key_ref, int key_idx)
{
	lua_State* L = state->L;
	key_idx = lua_absindex(L, key_idx);

	int child_ref = LookupChildRef(state.get(), parent_table_ref, key_idx);
	if (child_ref != LUA_REFNIL)
		return child_ref;

	PushValue(state.get(), parent_table_ref);
	if (lua_type(L, -1) != LUA_TTABLE)
	{
		lua_pop(L, 1);
		return LUA_REFNIL;
	}

	lua_pushvalue(L, key_idx);
	lua_gettable(L, -2);
	lua_replace(L, -2); // replace raw_table with raw value

	if (lua_isnil(L, -1))
	{
		lua_pop(L, 1);
		return LUA_REFNIL;
	}

	if (lua_type(L, -1) == LUA_TTABLE)
		NewTableProxy(state, root_key_ref);

	lua_rawgeti(L, LUA_REGISTRYINDEX, state->valuestore_ref);
	lua_pushvalue(L, -2);
	child_ref = luaL_ref(L, -2);
	lua_pop(L, 2); // pop valuestore and value/proxy

	EnsureTablestoreEntry(L, state.get(), parent_table_ref);
	lua_pushvalue(L, key_idx);
	lua_pushinteger(L, child_ref);
	lua_rawset(L, -3);
	lua_pop(L, 1);

	RecordSlotParentKey(L, state.get(), child_ref, parent_table_ref, key_idx);
	return child_ref;
}

static void PushTrackedChildValue(lua_State* L, const SharedPtr<LuaDataModelState>& state, int parent_table_ref, int root_key_ref, int key_idx)
{
	const int child_ref = GetOrCreateChildRef(state, parent_table_ref, root_key_ref, key_idx);
	if (child_ref == LUA_REFNIL)
	{
		lua_pushnil(L);
		return;
	}
	PushValue(state.get(), child_ref);
}

void LuaDataModelState::Close(lua_State* state_L, bool remove_from_context)
{
	if (closed)
		return;
	closed = true;

	lua_State* active_L = state_L ? state_L : L;
	if (active_L)
	{
		if (valuestore_ref != LUA_NOREF)
			luaL_unref(active_L, LUA_REGISTRYINDEX, valuestore_ref);
		if (tablestore_ref != LUA_NOREF)
			luaL_unref(active_L, LUA_REGISTRYINDEX, tablestore_ref);
		if (keystore_ref != LUA_NOREF)
			luaL_unref(active_L, LUA_REGISTRYINDEX, keystore_ref);
		if (slotparent_ref != LUA_NOREF)
			luaL_unref(active_L, LUA_REGISTRYINDEX, slotparent_ref);
		if (slotkey_ref != LUA_NOREF)
			luaL_unref(active_L, LUA_REGISTRYINDEX, slotkey_ref);
	}

	valuestore_ref = LUA_NOREF;
	tablestore_ref = LUA_NOREF;
	keystore_ref = LUA_NOREF;
	slotparent_ref = LUA_NOREF;
	slotkey_ref = LUA_NOREF;
	model_ref = LUA_NOREF;
	L = nullptr;

	Context* owning_context = context;
	String model_name = name;
	context = nullptr;

	if (remove_from_context && owning_context && !model_name.empty())
		owning_context->RemoveDataModel(model_name);

	object_def.reset();
}

// -- LuaObjectDef implementation --

bool LuaObjectDef::Get(void* ptr, Variant& variant)
{
	if (!state || state->closed || !state->L)
		return false;
	lua_State* L = state->L;
	const int ref = static_cast<int>(reinterpret_cast<intptr_t>(ptr));
	PushValue(state, ref);
	GetVariant(L, -1, &variant);
	lua_pop(L, 1);
	return true;
}

bool LuaObjectDef::Set(void* ptr, const Variant& variant)
{
	if (!state || state->closed || !state->L)
		return false;
	const int ref = static_cast<int>(reinterpret_cast<intptr_t>(ptr));
	if (ref == LUA_REFNIL)
		return false;
	lua_State* L = state->L;

	PushVariant(L, &variant);
	// Also synchronize back into the parent raw Lua table when this variable is a table field/element.
	lua_rawgeti(L, LUA_REGISTRYINDEX, state->slotparent_ref);
	lua_rawgeti(L, -1, ref);
	if (lua_type(L, -1) == LUA_TNUMBER)
	{
		const int parent_table_ref = static_cast<int>(lua_tointeger(L, -1));
		lua_pop(L, 2); // pop parent_table_ref and slotparent

		PushValue(state, parent_table_ref);
		if (lua_type(L, -1) == LUA_TTABLE)
		{
			lua_rawgeti(L, LUA_REGISTRYINDEX, state->slotkey_ref);
			lua_rawgeti(L, -1, ref);
			lua_replace(L, -2); // key
			if (!lua_isnil(L, -1))
			{
				lua_pushvalue(L, -3); // variant value
				lua_rawset(L, -3);    // parent_raw_table[key] = value
			}
			else
			{
				lua_pop(L, 1);
			}
		}
		lua_pop(L, 1); // pop parent_raw_table
	}
	else
	{
		lua_pop(L, 2);
	}

	SetValue(state, ref);
	return true;
}

int LuaObjectDef::Size(void* ptr)
{
	if (!state || state->closed || !state->L)
		return 0;
	lua_State* L = state->L;
	const int ref = static_cast<int>(reinterpret_cast<intptr_t>(ptr));
	PushValue(state, ref);
	TableProxy* proxy = ToTableProxy(L, -1);
	lua_pop(L, 1);

	if (!proxy || proxy->state.get() != state || proxy->table_ref == LUA_REFNIL)
		return 0;

	PushValue(state, proxy->table_ref);
	int size = 0;
	if (lua_type(L, -1) == LUA_TTABLE)
		size = static_cast<int>(luaL_len(L, -1));
	lua_pop(L, 1);
	return size;
}

DataVariable LuaObjectDef::Child(void* ptr, const DataAddressEntry& address)
{
	if (!state || state->closed || !state->L)
		return DataVariable{};
	lua_State* L = state->L;
	const int ref = static_cast<int>(reinterpret_cast<intptr_t>(ptr));

	PushValue(state, ref);
	TableProxy* proxy = ToTableProxy(L, -1);
	if (!proxy || proxy->state.get() != state || proxy->table_ref == LUA_REFNIL)
	{
		lua_pop(L, 1);
		return DataVariable{};
	}

	SharedPtr<LuaDataModelState> state_ref = proxy->state;
	const int table_ref = proxy->table_ref;
	const int root_key_ref = proxy->root_key_ref;
	lua_pop(L, 1);

	if (address.index == -1)
		lua_pushlstring(L, address.name.data(), address.name.size());
	else
		lua_pushinteger(L, static_cast<lua_Integer>(address.index) + 1);

	const int child_ref = GetOrCreateChildRef(state_ref, table_ref, root_key_ref, -1);
	lua_pop(L, 1);

	if (child_ref != LUA_REFNIL)
		return DataVariable(state->object_def.get(), reinterpret_cast<void*>(static_cast<intptr_t>(child_ref)));

	// Support `.size` on Lua tables/arrays when no explicit "size" key is defined on the table.
	if (address.index == -1 && address.name == "size")
	{
		PushValue(state, table_ref);
		int len = 0;
		if (lua_type(L, -1) == LUA_TTABLE)
			len = static_cast<int>(luaL_len(L, -1));
		lua_pop(L, 1);
		return DataVariable(&g_lua_literal_int_def, reinterpret_cast<void*>(static_cast<intptr_t>(len)));
	}

	return DataVariable{};
}

// -- TableProxy metamethods --

static int TableProxyGet(lua_State* L)
{
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy || !proxy->state || proxy->state->closed)
	{
		luaL_error(L, "DataModel closed");
		return 0;
	}

	PushTrackedChildValue(L, proxy->state, proxy->table_ref, proxy->root_key_ref, 2);
	return 1;
}

static int TableProxySet(lua_State* L)
{
	// 1 = table proxy, 2 = key, 3 = value
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy || !proxy->state || proxy->state->closed)
	{
		luaL_error(L, "DataModel closed");
		return 0;
	}

	SharedPtr<LuaDataModelState> state = proxy->state;
	const int table_ref = proxy->table_ref;
	const int root_key_ref = proxy->root_key_ref;

	// Unwrap TableProxy values to their underlying raw table.
	if (TableProxy* value_proxy = ToTableProxy(L, 3))
	{
		if (value_proxy->state && !value_proxy->state->closed && value_proxy->table_ref != LUA_REFNIL)
		{
			PushValue(value_proxy->state.get(), value_proxy->table_ref);
			lua_replace(L, 3);
		}
		else
		{
			lua_pushnil(L);
			lua_replace(L, 3);
		}
	}

	// Keep the underlying raw Lua table synchronized as the single source of truth.
	PushValue(state.get(), table_ref);
	const int raw_tbl_idx = lua_gettop(L);
	if (lua_type(L, raw_tbl_idx) != LUA_TTABLE)
	{
		lua_pop(L, 1);
		return 0;
	}

	lua_pushvalue(L, 2);
	lua_rawget(L, raw_tbl_idx);
	const bool prev_raw_nil = lua_isnil(L, -1);
	const bool raw_unchanged = lua_rawequal(L, -1, 3);
	lua_pop(L, 1);

	lua_pushvalue(L, 2);
	lua_pushvalue(L, 3);
	lua_rawset(L, raw_tbl_idx);
	lua_pop(L, 1); // pop raw_tbl

	const int child_ref = LookupChildRef(state.get(), table_ref, 2);

	if (lua_isnil(L, 3))
	{
		if (child_ref != LUA_REFNIL)
		{
			EnsureTablestoreEntry(L, state.get(), table_ref);
			lua_pushvalue(L, 2);
			lua_pushnil(L);
			lua_rawset(L, -3);
			lua_pop(L, 1);

			ClearSlotParentKey(L, state.get(), child_ref);

			lua_rawgeti(L, LUA_REGISTRYINDEX, state->valuestore_ref);
			luaL_unref(L, -1, child_ref);
			lua_pop(L, 1);

			DirtyRootKey(state.get(), root_key_ref);
		}
		else if (!prev_raw_nil)
		{
			DirtyRootKey(state.get(), root_key_ref);
		}
		return 0;
	}

	if (child_ref == LUA_REFNIL)
	{
		lua_pushvalue(L, 3);
		if (lua_type(L, -1) == LUA_TTABLE)
			NewTableProxy(state, root_key_ref);

		lua_rawgeti(L, LUA_REGISTRYINDEX, state->valuestore_ref);
		lua_pushvalue(L, -2);
		const int new_child_ref = luaL_ref(L, -2);
		lua_pop(L, 2);

		EnsureTablestoreEntry(L, state.get(), table_ref);
		lua_pushvalue(L, 2);
		lua_pushinteger(L, new_child_ref);
		lua_rawset(L, -3);
		lua_pop(L, 1);

		RecordSlotParentKey(L, state.get(), new_child_ref, table_ref, 2);
		DirtyRootKey(state.get(), root_key_ref);
		return 0;
	}

	if (raw_unchanged)
	{
		// Primitives identical or self-assigning the same raw table reference.
		PushValue(state.get(), child_ref);
		bool cached_matches = lua_rawequal(L, -1, 3) != 0;
		if (!cached_matches)
		{
			if (TableProxy* existing_proxy = ToTableProxy(L, -1))
			{
				PushValue(state.get(), existing_proxy->table_ref);
				cached_matches = lua_rawequal(L, -1, 3) != 0;
				lua_pop(L, 1);
			}
		}
		lua_pop(L, 1);
		if (cached_matches)
			return 0;
	}

	lua_pushvalue(L, 3);
	if (lua_type(L, -1) == LUA_TTABLE)
		NewTableProxy(state, root_key_ref);
	SetValue(state.get(), child_ref);

	DirtyRootKey(state.get(), root_key_ref);
	return 0;
}

static int TableProxyLen(lua_State* L)
{
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy || !proxy->state || proxy->state->closed)
	{
		luaL_error(L, "DataModel closed");
		return 0;
	}

	PushValue(proxy->state.get(), proxy->table_ref);
	lua_Integer len = 0;
	if (lua_type(L, -1) == LUA_TTABLE)
		len = luaL_len(L, -1);
	lua_pop(L, 1);
	lua_pushinteger(L, len);
	return 1;
}

static int TableProxyPairsNext(lua_State* L)
{
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy || !proxy->state || proxy->state->closed)
		return 0;

	SharedPtr<LuaDataModelState> state = proxy->state;
	PushValue(state.get(), proxy->table_ref);
	const int raw_tbl_idx = lua_gettop(L);
	if (lua_type(L, raw_tbl_idx) != LUA_TTABLE)
	{
		lua_pop(L, 1);
		return 0;
	}

	lua_pushvalue(L, 2); // previous key (or nil)
	if (lua_next(L, raw_tbl_idx) == 0)
	{
		lua_pop(L, 1);
		return 0;
	}

	// Stack: [raw_tbl, next_key, raw_value]
	lua_pop(L, 1); // discard raw_value; fetch tracked value instead
	PushTrackedChildValue(L, state, proxy->table_ref, proxy->root_key_ref, -1);
	lua_remove(L, raw_tbl_idx);
	return 2;
}

static int TableProxyPairs(lua_State* L)
{
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy || !proxy->state || proxy->state->closed)
	{
		luaL_error(L, "DataModel closed");
		return 0;
	}

	lua_pushcfunction(L, TableProxyPairsNext);
	lua_pushvalue(L, 1);
	lua_pushnil(L);
	return 3;
}

static int TableProxyIpairsNext(lua_State* L)
{
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy || !proxy->state || proxy->state->closed)
		return 0;

	const lua_Integer next_index = luaL_checkinteger(L, 2) + 1;
	lua_pushinteger(L, next_index);
	PushTrackedChildValue(L, proxy->state, proxy->table_ref, proxy->root_key_ref, -1);
	if (lua_isnil(L, -1))
	{
		lua_pop(L, 2);
		return 0;
	}
	return 2;
}

static int TableProxyIpairs(lua_State* L)
{
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy || !proxy->state || proxy->state->closed)
	{
		luaL_error(L, "DataModel closed");
		return 0;
	}

	lua_pushcfunction(L, TableProxyIpairsNext);
	lua_pushvalue(L, 1);
	lua_pushinteger(L, 0);
	return 3;
}

static int TableProxyGc(lua_State* L)
{
	TableProxy* proxy = ToTableProxy(L, 1);
	if (!proxy)
		return 0;

	if (proxy->state && !proxy->state->closed && proxy->state->L == L && proxy->table_ref != LUA_NOREF)
	{
		if (proxy->state->valuestore_ref != LUA_NOREF)
		{
			lua_rawgeti(L, LUA_REGISTRYINDEX, proxy->state->valuestore_ref);
			lua_pushnil(L);
			lua_rawseti(L, -2, proxy->table_ref);
			lua_pop(L, 1);
		}
		if (proxy->state->tablestore_ref != LUA_NOREF)
		{
			lua_rawgeti(L, LUA_REGISTRYINDEX, proxy->state->tablestore_ref);
			lua_pushnil(L);
			lua_rawseti(L, -2, proxy->table_ref);
			lua_pop(L, 1);
		}
	}

	proxy->table_ref = LUA_NOREF;
	proxy->~TableProxy();
	return 0;
}

static TableProxy* NewTableProxy(const SharedPtr<LuaDataModelState>& state, int root_key_ref)
{
	// Expects raw table at top of stack; replaces it with the new TableProxy userdata.
	lua_State* L = state->L;

	lua_rawgeti(L, LUA_REGISTRYINDEX, state->valuestore_ref);
	lua_pushvalue(L, -2);
	const int table_ref = luaL_ref(L, -2);
	lua_pop(L, 2); // pop valuestore and raw table

	lua_rawgeti(L, LUA_REGISTRYINDEX, state->tablestore_ref);
	lua_newtable(L);
	lua_rawseti(L, -2, table_ref);
	lua_pop(L, 1);

	void* mem = lua_newuserdata(L, sizeof(TableProxy));
	TableProxy* proxy = new (mem) TableProxy{state, table_ref, root_key_ref};

	if (luaL_newmetatable(L, RMLTABLEPROXY))
	{
		luaL_Reg l[] = {
			{"__index", TableProxyGet},
			{"__newindex", TableProxySet},
			{"__len", TableProxyLen},
			{"__pairs", TableProxyPairs},
			{"__ipairs", TableProxyIpairs},
			{"__gc", TableProxyGc},
			{nullptr, nullptr},
		};
		luaL_setfuncs(L, l, 0);
	}
	lua_setmetatable(L, -2);

	return proxy;
}

// -- Root DataModel bindings & metamethods --

static void BindVariable(const SharedPtr<LuaDataModelState>& state, bool mark_dirty)
{
	// Stack: -2 = key, -1 = value. Leaves stack balanced (-2 = key, -1 = value).
	lua_State* L = state->L;

	// Root data model variable names must be strings. Copy key before lua_tostring to keep lua_next safe.
	lua_pushvalue(L, -2);
	const char* key_cstr = lua_tostring(L, -1);
	String key = key_cstr ? String(key_cstr) : String();
	lua_pop(L, 1);
	if (key.empty())
		return;

	if (TableProxy* existing_proxy = ToTableProxy(L, -1))
	{
		if (existing_proxy->state && !existing_proxy->state->closed && existing_proxy->table_ref != LUA_REFNIL)
		{
			lua_pop(L, 1);
			PushValue(existing_proxy->state.get(), existing_proxy->table_ref);
		}
		else
		{
			lua_pop(L, 1);
			lua_pushnil(L);
		}
	}

	const bool is_function = (lua_type(L, -1) == LUA_TFUNCTION);

	lua_rawgeti(L, LUA_REGISTRYINDEX, state->valuestore_ref);
	lua_pushvalue(L, -2);
	TableProxy* value_proxy = (lua_type(L, -1) == LUA_TTABLE) ? NewTableProxy(state, LUA_REFNIL) : nullptr;
	const int ref = luaL_ref(L, -2);
	if (value_proxy != nullptr)
		value_proxy->root_key_ref = ref;
	lua_pop(L, 1); // pop valuestore

	EnsureTablestoreEntry(L, state.get(), state->model_ref);
	lua_pushvalue(L, -3); // key
	lua_pushinteger(L, ref);
	lua_rawset(L, -3);
	lua_pop(L, 1);

	lua_rawgeti(L, LUA_REGISTRYINDEX, state->keystore_ref);
	lua_pushvalue(L, -3); // key
	lua_rawseti(L, -2, ref);
	lua_pop(L, 1);

	if (is_function)
	{
		state->constructor.BindEventCallback(key, [state, ref](DataModelHandle, Event& event, const VariantList& varlist) {
			if (state->closed || !state->L)
				return;
			lua_State* cb_L = state->L;
			PushValue(state.get(), ref);
			luabind::invoke(
				cb_L,
				[&]() {
					LuaType<Event>::push(cb_L, &event);
					for (const auto& variant : varlist)
						PushVariant(cb_L, &variant);
					lua_call(cb_L, static_cast<int>(varlist.size()) + 1, 0);
				},
				1);
		});

		state->constructor.BindTransformFunc(key, [state, ref](const VariantList& arguments) -> Variant {
			Variant out_result;
			if (state->closed || !state->L)
				return out_result;
			lua_State* cb_L = state->L;
			const int top = lua_gettop(cb_L);
			PushValue(state.get(), ref);
			if (lua_type(cb_L, -1) == LUA_TFUNCTION)
				luabind::invoke_transform(cb_L, lua_gettop(cb_L), arguments, out_result);
			lua_settop(cb_L, top);
			return out_result;
		});
	}
	else
	{
		state->constructor.BindCustomDataVariable(key, DataVariable(state->object_def.get(), reinterpret_cast<void*>(static_cast<intptr_t>(ref))));
		if (mark_dirty)
			state->handle.DirtyVariable(key);
	}
}

static int lDataModelGet(lua_State* L)
{
	// 1 = data model, 2 = key
	LuaDataModelUserdata* ud = ToDataModelUserdata(L, 1);
	if (!ud || !ud->state || ud->state->closed)
	{
		luaL_error(L, "DataModel closed");
		return 0;
	}

	SharedPtr<LuaDataModelState> state = ud->state;
	const int child_ref = LookupChildRef(state.get(), state->model_ref, 2);
	if (child_ref == LUA_REFNIL)
	{
		lua_pushnil(L);
		return 1;
	}

	PushValue(state.get(), child_ref);
	if (lua_type(L, -1) == LUA_TTABLE)
	{
		NewTableProxy(state, child_ref);
		lua_pushvalue(L, -1);
		SetValue(state.get(), child_ref);
	}

	return 1;
}

static int lDataModelSet(lua_State* L)
{
	// 1 = data model, 2 = key, 3 = value
	LuaDataModelUserdata* ud = ToDataModelUserdata(L, 1);
	if (!ud || !ud->state || ud->state->closed)
	{
		luaL_error(L, "DataModel closed");
		return 0;
	}

	SharedPtr<LuaDataModelState> state = ud->state;
	const int child_ref = LookupChildRef(state.get(), state->model_ref, 2);

	if (child_ref == LUA_REFNIL)
	{
		if (lua_isnil(L, 3))
			return 0;
		lua_pushvalue(L, 2);
		lua_pushvalue(L, 3);
		BindVariable(state, true);
		lua_pop(L, 2);
		return 0;
	}

	lua_pushvalue(L, 3);
	if (TableProxy* value_proxy = ToTableProxy(L, -1))
	{
		lua_pop(L, 1);
		if (value_proxy->state && !value_proxy->state->closed && value_proxy->table_ref != LUA_REFNIL)
			PushValue(value_proxy->state.get(), value_proxy->table_ref);
		else
			lua_pushnil(L);
	}

	if (lua_type(L, -1) == LUA_TTABLE)
		NewTableProxy(state, child_ref);
	SetValue(state.get(), child_ref);

	DirtyRootKey(state.get(), child_ref);
	return 0;
}

static int lDataModelGc(lua_State* L)
{
	LuaDataModelUserdata* ud = ToDataModelUserdata(L, 1);
	if (ud)
		ud->~LuaDataModelUserdata();
	return 0;
}

// Pushes registry[DATAMODELS_REGISTRY_KEY] (creating if needed and create_if_missing is true).
static bool PushDataModelsRootTable(lua_State* L, bool create_if_missing)
{
	lua_pushstring(L, DATAMODELS_REGISTRY_KEY);
	lua_rawget(L, LUA_REGISTRYINDEX);
	if (lua_type(L, -1) == LUA_TTABLE)
		return true;

	lua_pop(L, 1);
	if (!create_if_missing)
		return false;

	lua_newtable(L);
	lua_pushstring(L, DATAMODELS_REGISTRY_KEY);
	lua_pushvalue(L, -2);
	lua_rawset(L, LUA_REGISTRYINDEX);
	return true;
}

// Pushes registry[DATAMODELS_REGISTRY_KEY][context] (creating if needed and create_if_missing is true).
static bool PushContextDataModelsTable(lua_State* L, Context* context, bool create_if_missing)
{
	if (!PushDataModelsRootTable(L, create_if_missing))
		return false;

	lua_pushlightuserdata(L, context);
	lua_rawget(L, -2);
	if (lua_type(L, -1) == LUA_TTABLE)
	{
		lua_replace(L, -2);
		return true;
	}

	lua_pop(L, 1);
	if (!create_if_missing)
	{
		lua_pop(L, 1);
		return false;
	}

	lua_newtable(L);
	lua_pushlightuserdata(L, context);
	lua_pushvalue(L, -2);
	lua_rawset(L, -4);
	lua_replace(L, -2);
	return true;
}

static void DetachModelFromRegistry(lua_State* L, Context* context, const String& name, bool remove_from_context)
{
	if (!L || !context)
		return;

	const int top = lua_gettop(L);
	if (!PushContextDataModelsTable(L, context, false))
		return;

	lua_pushlstring(L, name.data(), name.size());
	lua_rawget(L, -2);
	LuaDataModelUserdata* ud = ToDataModelUserdata(L, -1);
	SharedPtr<LuaDataModelState> state = ud ? ud->state : nullptr;
	lua_pop(L, 1); // pop userdata

	if (state)
	{
		lua_pushlstring(L, name.data(), name.size());
		lua_pushnil(L);
		lua_rawset(L, -3);
		lua_settop(L, top);
		state->Close(L, remove_from_context);
		return;
	}

	lua_settop(L, top);
}

} // namespace

bool OpenLuaDataModel(lua_State* L, Context* context, int name_index, int table_index)
{
	if (!L || !context)
		return false;

	name_index = lua_absindex(L, name_index);
	table_index = lua_absindex(L, table_index);

	const String name = luaL_checkstring(L, name_index);
	luaL_checktype(L, table_index, LUA_TTABLE);

	// If a Lua data model with this name is already open on this context, cleanly close it before reopening.
	DetachModelFromRegistry(L, context, name, true);

	DataModelConstructor constructor = context->CreateDataModel(name);
	if (!constructor)
	{
		constructor = context->GetDataModel(name);
		if (!constructor)
			return false;
	}

	SharedPtr<LuaDataModelState> state = MakeShared<LuaDataModelState>();
	state->L = L;
	state->context = context;
	state->name = name;
	state->constructor = constructor;
	state->handle = constructor.GetModelHandle();
	state->object_def = MakeUnique<LuaObjectDef>(state.get());

	void* mem = lua_newuserdata(L, sizeof(LuaDataModelUserdata));
	new (mem) LuaDataModelUserdata{state};
	const int model_ud_idx = lua_gettop(L);

	if (luaL_newmetatable(L, RMLDATAMODEL))
	{
		luaL_Reg l[] = {
			{"__index", lDataModelGet},
			{"__newindex", lDataModelSet},
			{"__gc", lDataModelGc},
			{nullptr, nullptr},
		};
		luaL_setfuncs(L, l, 0);
	}
	lua_setmetatable(L, model_ud_idx);

	lua_newtable(L);
	lua_pushvalue(L, model_ud_idx);
	state->model_ref = luaL_ref(L, -2);
	state->valuestore_ref = luaL_ref(L, LUA_REGISTRYINDEX);

	lua_newtable(L);
	lua_newtable(L);
	lua_rawseti(L, -2, state->model_ref);
	state->tablestore_ref = luaL_ref(L, LUA_REGISTRYINDEX);

	lua_newtable(L);
	state->keystore_ref = luaL_ref(L, LUA_REGISTRYINDEX);

	lua_newtable(L);
	state->slotparent_ref = luaL_ref(L, LUA_REGISTRYINDEX);

	lua_newtable(L);
	state->slotkey_ref = luaL_ref(L, LUA_REGISTRYINDEX);

	lua_pushnil(L);
	while (lua_next(L, table_index) != 0)
	{
		BindVariable(state, false);
		lua_pop(L, 1);
	}

	PushContextDataModelsTable(L, context, true);
	lua_pushlstring(L, name.data(), name.size());
	lua_pushvalue(L, model_ud_idx);
	lua_rawset(L, -3);
	lua_pop(L, 1); // pop context datamodels table

	return true;
}

void CloseLuaDataModel(lua_State* L, Context* context, int name_index)
{
	if (!L || !context)
		return;

	const String name = luaL_checkstring(L, name_index);
	DetachModelFromRegistry(L, context, name, true);
}

void OnLuaDataModelDestroy(lua_State* L, Context* context, const String& name)
{
	DetachModelFromRegistry(L, context, name, false);
}

void CloseAllLuaDataModels(lua_State* L)
{
	if (!L)
		return;

	const int top = lua_gettop(L);
	if (!PushDataModelsRootTable(L, false))
		return;

	Vector<SharedPtr<LuaDataModelState>> active_states;
	const int root_idx = lua_gettop(L);

	lua_pushnil(L);
	while (lua_next(L, root_idx) != 0)
	{
		if (lua_type(L, -1) == LUA_TTABLE)
		{
			const int ctx_tbl_idx = lua_gettop(L);
			lua_pushnil(L);
			while (lua_next(L, ctx_tbl_idx) != 0)
			{
				if (LuaDataModelUserdata* ud = ToDataModelUserdata(L, -1); ud && ud->state)
					active_states.push_back(ud->state);
				lua_pop(L, 1);
			}
		}
		lua_pop(L, 1);
	}

	lua_pushstring(L, DATAMODELS_REGISTRY_KEY);
	lua_pushnil(L);
	lua_rawset(L, LUA_REGISTRYINDEX);
	lua_settop(L, top);

	for (SharedPtr<LuaDataModelState>& state : active_states)
		state->Close(L, false);
}

} // namespace Lua
} // namespace Rml
