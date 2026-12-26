#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlSelect.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Lua/IncludeLua.h>
#include <RmlUi/Lua/Interpreter.h>
#include <RmlUi/Lua/Lua.h>
#include <doctest.h>

using namespace Rml;

namespace {

static int g_custom_error_handler_calls = 0;
static String g_custom_error_last_msg;

static int CustomTestErrorHandler(lua_State* L)
{
	++g_custom_error_handler_calls;
	const char* msg = lua_tostring(L, 1);
	g_custom_error_last_msg = msg ? msg : "";
	lua_pushfstring(L, "[CUSTOM_ERR] %s", msg ? msg : "(nil)");
	return 1;
}

} // namespace

TEST_CASE("lua.plugin.shutdown_reinit_and_instancer_restoration")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementInstancer* original_body_instancer = Factory::GetElementInstancer("body");
	EventListenerInstancer* original_listener_instancer = Factory::GetEventListenerInstancer();

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);

	const int initial_top = lua_gettop(L);

	// First initialise -> use -> explicit Shutdown() while Core stays alive.
	Rml::Lua::Initialise(L);
	CHECK(lua_gettop(L) == initial_top);
	CHECK(Factory::GetElementInstancer("body") != original_body_instancer);
	CHECK(Factory::GetEventListenerInstancer() != original_listener_instancer);

	CHECK(Rml::Lua::Interpreter::DoString("x_phase1 = 42"));
	CHECK(Rml::Lua::Interpreter::GetLuaState() == L);

	// Explicit Shutdown restores instancers, leaves Lua stack balanced, and tolerates repeated calls.
	Rml::Lua::Shutdown();
	CHECK(Rml::Lua::Interpreter::GetLuaState() == nullptr);
	CHECK(Factory::GetElementInstancer("body") == original_body_instancer);
	CHECK(Factory::GetEventListenerInstancer() == original_listener_instancer);
	CHECK(lua_gettop(L) == initial_top);
	Rml::Lua::Shutdown(); // idempotent no-op

	// Post-shutdown Interpreter calls fail gracefully without crashing.
	CHECK(!Rml::Lua::Interpreter::DoString("return 1"));
	CHECK(!Rml::Lua::Interpreter::LoadString("return 1"));
	CHECK(!Rml::Lua::Interpreter::ExecuteCall(0, 0));

	// Re-initialise with the SAME external lua_State — stack must remain balanced and globals intact!
	Rml::Lua::Initialise(L);
	CHECK(lua_gettop(L) == initial_top);
	CHECK(Rml::Lua::Interpreter::DoString("assert(x_phase1 == 42)"));

	// Load a Lua document, test SelectOptionsProxy safety after select destruction + type-checked LuaType::check.
	static const String rml = R"(<rml><head>
		<link type="text/rcss" href="/assets/rml.rcss"/>
		<style>body { font-family: LatoLatin; font-size: 14px; }</style>
	</head><body>
		<div id="box"/>
		<select id="sel"><option value="v1">One</option></select>
	</body></rml>)";

	ElementDocument* doc = context->LoadDocumentFromMemory(rml);
	REQUIRE(doc);
	doc->Show();
	context->Update();

	// SelectOptionsProxy must not UAF after <select> is removed and destroyed.
	CHECK(Rml::Lua::Interpreter::DoString(R"(
		local d = rmlui.contexts[1].documents[1]
		local sel = Element.As.ElementFormControlSelect(d:GetElementById("sel"))
		assert(sel ~= nil)
		saved_opts = sel.options
		assert(saved_opts[1].value == "v1")
		-- Element.RemoveChild(nil) must return nil cleanly without crashing.
		assert(d:RemoveChild(nil) == nil)
		-- Destroy the select element while Lua still holds saved_opts; indexing must safely return nil without UAF.
		local removed = d:RemoveChild(sel)
		sel = nil
		removed = nil
		collectgarbage("collect")
		collectgarbage("collect")
		assert(saved_opts[1] == nil)
	)"));

	// Type-checked LuaType<Document>::check must safely reject a plain <div> instead of UB static_cast.
	CHECK(Rml::Lua::Interpreter::DoString(R"(
		local d = rmlui.contexts[1].documents[1]
		local box = d:GetElementById("box")
		-- Document.PullToFront checks rmlui_dynamic_cast<Document*>; passing a div safely no-ops instead of UB.
		Document.PullToFront(box)
		assert(d:GetElementById("box") ~= nil)
	)"));

	doc->Close();
	context->Update();

	Rml::Lua::Shutdown();
	CHECK(lua_gettop(L) == initial_top);
	TestsShell::ShutdownShell();
	lua_close(L);
}

TEST_CASE("lua.plugin.custom_error_handler")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);
	TestsSystemInterface* sys = TestsShell::GetTestsSystemInterface();
	REQUIRE(sys);

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);

	g_custom_error_handler_calls = 0;
	g_custom_error_last_msg.clear();

	Rml::Lua::Options options;
	options.error_handler = &CustomTestErrorHandler;
	Rml::Lua::Initialise(L, options);

	TestsShell::SetNumExpectedWarnings(1);
	CHECK(!Rml::Lua::Interpreter::DoString("error('boom_from_dostring')"));
	CHECK(g_custom_error_handler_calls == 1);
	CHECK(g_custom_error_last_msg.find("boom_from_dostring") != String::npos);
	REQUIRE(!sys->GetLoggedWarnings().empty());
	CHECK(sys->GetLoggedWarnings().back().find("[CUSTOM_ERR]") != String::npos);
	TestsShell::SetNumExpectedWarnings(0);

	// Data model transform/event errors also route through Options::error_handler.
	CHECK(Rml::Lua::Interpreter::DoString(R"(
		err_model = rmlui.contexts[1]:OpenDataModel("err_m", {
			x = "hi",
			bad_xf = function() error("boom_from_transform") end,
		})
	)"));

	TestsShell::SetNumExpectedWarnings(1);
	static const String rml = R"(<rml><head><title>Err</title><style>body { font-family: LatoLatin; }</style></head><body>
		<div data-model="err_m"><span id="s">{{ x | bad_xf }}</span></div>
	</body></rml>)";
	ElementDocument* doc = context->LoadDocumentFromMemory(rml);
	REQUIRE(doc);
	doc->Show();
	context->Update();
	CHECK(g_custom_error_handler_calls == 2);
	CHECK(g_custom_error_last_msg.find("boom_from_transform") != String::npos);
	TestsShell::SetNumExpectedWarnings(0);

	doc->Close();
	context->Update();
	Rml::Lua::Shutdown();
	TestsShell::ShutdownShell();
	lua_close(L);
}
