#include "LuaPlugin.h"
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Lua/Lua.h>

namespace Rml {
namespace Lua {

void Initialise()
{
	::Rml::Lua::Initialise(nullptr);
}

void Initialise(lua_State* lua_state, const Options& options)
{
	if (LuaPlugin::GetInstance() != nullptr)
	{
		Log::Message(Log::LT_WARNING, "Rml::Lua::Initialise() called while the Lua plugin is already initialised.");
		return;
	}
	::Rml::RegisterPlugin(new LuaPlugin(lua_state, options));
}

void Shutdown()
{
	if (LuaPlugin* plugin = LuaPlugin::GetInstance())
	{
		::Rml::UnregisterPlugin(plugin);
		// If Rml::Initialise() was not active, UnregisterPlugin did not invoke OnShutdown().
		if (LuaPlugin::GetInstance() == plugin)
			plugin->Shutdown();
	}
}

} // namespace Lua
} // namespace Rml
