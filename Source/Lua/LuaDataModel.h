#pragma once

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Types.h>
#include <RmlUi/Lua/IncludeLua.h>

namespace Rml {
namespace Lua {

struct LuaDataModel;

// Create or Get a DataModel in L, return false on fail
bool OpenLuaDataModel(lua_State* L, Rml::Context* context, int name_index, int table_index);
// Close a DataModel
void CloseLuaDataModel(lua_State* L, Rml::Context* context, int name_index);
// Called by LuaPlugin when a Core DataModel is destroyed (e.g. Context::RemoveDataModel or Context destruction)
void OnLuaDataModelDestroy(lua_State* L, Rml::Context* context, const String& name);
// Called by LuaPlugin::OnShutdown to cleanly detach all Lua-owned data models before state teardown
void CloseAllLuaDataModels(lua_State* L);

} // namespace Lua
} // namespace Rml
