#include "LuaPlugin.h"
#include "LuaDataModel.h"
#include "LuaDocumentElementInstancer.h"
#include "LuaEventListenerInstancer.h"
#include "RmlUi.h"
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Lua/Lua.h>
#include <RmlUi/Lua/Utilities.h>
// the types I made
#include "ContextDocumentsProxy.h"
#include "ElementAttributesProxy.h"
#include "ElementChildNodesProxy.h"
#include "ElementInstancer.h"
#include "ElementStyleProxy.h"
#include "EventParametersProxy.h"
#include "GlobalLuaFunctions.h"
#include "Log.h"
#include "RmlUiContextsProxy.h"
#include <RmlUi/Lua/Colourb.h>
#include <RmlUi/Lua/Colourf.h>
#include <RmlUi/Lua/Context.h>
#include <RmlUi/Lua/Document.h>
#include <RmlUi/Lua/Element.h>
#include <RmlUi/Lua/ElementText.h>
#include <RmlUi/Lua/Event.h>
#include <RmlUi/Lua/Vector2f.h>
#include <RmlUi/Lua/Vector2i.h>
// Control types
#include "Elements/SelectOptionsProxy.h"
#include <RmlUi/Lua/Elements/ElementForm.h>
#include <RmlUi/Lua/Elements/ElementFormControl.h>
#include <RmlUi/Lua/Elements/ElementFormControlInput.h>
#include <RmlUi/Lua/Elements/ElementFormControlSelect.h>
#include <RmlUi/Lua/Elements/ElementFormControlTextArea.h>
#include <RmlUi/Lua/Elements/ElementTabSet.h>

namespace Rml {
namespace Lua {

static lua_State* g_L = nullptr;
static LuaPlugin* g_plugin = nullptr;
static const Options g_default_options = {};

/** This will populate the global Lua table with all of the Lua core types by calling LuaType<T>::Register
@remark This is called automatically by LuaPlugin::OnInitialise(). */
static void RegisterTypes(const Options& options);

LuaPlugin::LuaPlugin(lua_State* lua_state, const Options& options) : options(options)
{
	RMLUI_ASSERT(g_L == nullptr);
	RMLUI_ASSERT(g_plugin == nullptr);
	g_L = lua_state;
	g_plugin = this;
}

int LuaPlugin::GetEventClasses()
{
	return EVT_BASIC | EVT_DATA_MODEL;
}

void LuaPlugin::OnInitialise()
{
	if (initialised)
		return;
	initialised = true;

	if (g_L == nullptr)
	{
		Log::Message(Log::LT_INFO, "Loading Lua plugin using a new Lua state.");
		g_L = luaL_newstate();
		luaL_openlibs(g_L);
		owns_lua_state = true;
	}
	else
	{
		Log::Message(Log::LT_INFO, "Loading Lua plugin using the provided Lua state.");
		owns_lua_state = false;
	}
	RegisterTypes(options);

	previous_body_instancer = Factory::GetElementInstancer("body");
	previous_event_listener_instancer = Factory::GetEventListenerInstancer();

	lua_document_element_instancer = new LuaDocumentElementInstancer();
	lua_event_listener_instancer = new LuaEventListenerInstancer();
	Factory::RegisterElementInstancer("body", lua_document_element_instancer);
	Factory::RegisterEventListenerInstancer(lua_event_listener_instancer);
}

void LuaPlugin::Shutdown()
{
	OnShutdown();
}

void LuaPlugin::OnDataModelDestroy(Context* context, const String& name)
{
	if (g_L)
		OnLuaDataModelDestroy(g_L, context, name);
}

void LuaPlugin::OnShutdown()
{
	if (lua_document_element_instancer && lua_document_element_instancer->GetActiveDocumentCount() > 0)
	{
		Log::Message(Log::LT_WARNING,
			"Rml::Lua::Shutdown() called while %d LuaDocument(s) are still alive. Unload Lua documents before shutting down the Lua plugin.",
			lua_document_element_instancer->GetActiveDocumentCount());
	}

	if (g_L)
	{
		CloseAllLuaDataModels(g_L);

		// Release any Lua-owned ScriptPtr<Element> objects while element instancers and memory pools are still alive.
		{
			int top = lua_gettop(g_L);
			lua_getfield(g_L, LUA_REGISTRYINDEX, UNIQUE_REF_TABLE_NAME);
			if (lua_istable(g_L, -1))
			{
				lua_pushnil(g_L);
				while (lua_next(g_L, -2) != 0)
				{
					if (ScriptPtr<Element>* script_ptr = LuaType<Element>::check_script_ptr(g_L, -1))
					{
						if (script_ptr->IsOwner())
							script_ptr->reset();
					}
					lua_pop(g_L, 1); // pop value, keep key
				}
			}
			lua_settop(g_L, top);
		}

		LuaRmlUiResetGlobalRefs(g_L);

		if (owns_lua_state)
			lua_close(g_L);
	}

	// Restore factory instancers in reverse order if we still own the active slot.
	for (auto it = registered_tag_instancers.rbegin(); it != registered_tag_instancers.rend(); ++it)
	{
		if (it->previous && Factory::GetElementInstancer(it->tag) == it->registered)
			Factory::RegisterElementInstancer(it->tag, it->previous);
	}
	registered_tag_instancers.clear();

	if (lua_document_element_instancer && previous_body_instancer && Factory::GetElementInstancer("body") == lua_document_element_instancer)
		Factory::RegisterElementInstancer("body", previous_body_instancer);

	if (lua_event_listener_instancer && Factory::GetEventListenerInstancer() == lua_event_listener_instancer)
		Factory::RegisterEventListenerInstancer(previous_event_listener_instancer);

	if (lua_document_element_instancer && lua_document_element_instancer->GetActiveDocumentCount() > 0)
		lua_document_element_instancer->MarkForDeferredDelete();
	else
		delete lua_document_element_instancer;
	delete lua_event_listener_instancer;
	lua_document_element_instancer = nullptr;
	lua_event_listener_instancer = nullptr;
	previous_body_instancer = nullptr;
	previous_event_listener_instancer = nullptr;

	g_L = nullptr;
	if (g_plugin == this)
		g_plugin = nullptr;

	delete this;
}

static void RegisterTypes(const Options& options)
{
	RMLUI_ASSERT(g_L);
	lua_State* L = g_L;

	// Create unique ref storage table as a weak-value table in the registry
	lua_newtable(L); // [1] = {}
	lua_newtable(L); // [2] = {}
	lua_pushstring(L, "v");
	lua_setfield(L, -2, "__mode"); // [2].__mode = "v"
	lua_setmetatable(L, -2);       // setmetatable([1], [2])
	lua_setfield(L, LUA_REGISTRYINDEX, UNIQUE_REF_TABLE_NAME);

	LuaType<Vector2i>::Register(L);
	LuaType<Vector2f>::Register(L);
	LuaType<Colourf>::Register(L);
	LuaType<Colourb>::Register(L);
	LuaType<Log>::Register(L);
	LuaType<ElementStyleProxy>::Register(L);
	LuaType<Element>::Register(L);
	// things that inherit from Element
	LuaType<Document>::Register(L);
	LuaType<ElementText>::Register(L);
	LuaType<Event>::Register(L);
	LuaType<Context>::Register(L);
	LuaType<LuaRmlUi>::Register(L);
	LuaType<LuaElementInstancer>::Register(L);
	// Proxy tables
	LuaType<ContextDocumentsProxy>::Register(L);
	LuaType<EventParametersProxy>::Register(L);
	LuaType<ElementAttributesProxy>::Register(L);
	LuaType<ElementChildNodesProxy>::Register(L);
	LuaType<RmlUiContextsProxy>::Register(L);
	OverrideLuaGlobalFunctions(L, options.replace_print);
	// push the global variable "rmlui" to use the "RmlUi" methods
	LuaRmlUiPushrmluiGlobal(L);

	// Control types
	LuaType<ElementForm>::Register(L);
	LuaType<ElementFormControl>::Register(L);
	// Inherits from ElementFormControl
	LuaType<ElementFormControlSelect>::Register(L);
	LuaType<ElementFormControlInput>::Register(L);
	LuaType<ElementFormControlTextArea>::Register(L);
	LuaType<ElementTabSet>::Register(L);
	// proxy tables
	LuaType<SelectOptionsProxy>::Register(L);
}

lua_State* LuaPlugin::GetLuaState()
{
	return g_L;
}

LuaPlugin* LuaPlugin::GetInstance()
{
	return g_plugin;
}

const Options& LuaPlugin::GetOptions()
{
	return g_plugin ? g_plugin->options : g_default_options;
}

void LuaPlugin::RegisterTagInstancer(const String& tag, ElementInstancer* instancer)
{
	const String lower_tag = StringUtilities::ToLower(tag);
	if (g_plugin)
	{
		ElementInstancer* previous = Factory::GetElementInstancer(lower_tag);
		g_plugin->registered_tag_instancers.push_back(SavedTagInstancer{lower_tag, previous, instancer});
	}
	Factory::RegisterElementInstancer(lower_tag, instancer);
}

} // namespace Lua
} // namespace Rml
