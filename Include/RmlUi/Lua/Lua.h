#pragma once

#include "Header.h"

typedef struct lua_State lua_State;

namespace Rml {
namespace Lua {

	/** Initialise the Lua plugin.
	    @remark This is equivalent to calling Initialise(nullptr). */
	RMLUILUA_API void Initialise();

	/** Options for initializing the Lua plugin. */
	struct Options {
		/// Replace the global 'print' function with one that writes to the RmlUi log. Disable this to keep the
		/// application's own 'print' in the Lua state.
		bool replace_print = true;
		/// Optional custom Lua error handler (signature matching lua_CFunction, passed as msgh to lua_pcall).
		/// When nullptr, RmlUi uses its default traceback error handler.
		int (*error_handler)(lua_State* L) = nullptr;
	};

	/** Initialise the Lua plugin and add RmlUi to an existing Lua state if one is provided.
	 @remark If nullptr is passed as an argument, the plugin will automatically create the lua state during initialisation
	   and close the state during the call to Rml::Shutdown() or Rml::Lua::Shutdown(). Otherwise, if a Lua state is
	   provided, the user is responsible for closing the provided Lua state after the plugin has been shut down.
	 @remark The plugin registers the "body" tag to generate a LuaDocument rather than an ElementDocument. */
	RMLUILUA_API void Initialise(lua_State* L, const Options& options = Options());

	/** Shut down the Lua plugin, releasing Lua-owned data models, restoring factory instancers, and closing the
	    Lua state if it was created by the plugin. Safe to call before Rml::Shutdown() or multiple times. */
	RMLUILUA_API void Shutdown();

} // namespace Lua
} // namespace Rml
