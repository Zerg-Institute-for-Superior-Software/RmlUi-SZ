#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Lua/IncludeLua.h>
#include <RmlUi/Lua/Interpreter.h>
#include <RmlUi/Lua/Lua.h>
#include <doctest.h>

using namespace Rml;

TEST_CASE("lua.event_listener.invalid_inline_code")
{
	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);
	Rml::Lua::Initialise(L);

	const int stack_before = lua_gettop(L);

	// Invalid Lua syntax in an inline event attribute logs one compile warning,
	// leaves the Lua stack balanced, and does not error again when the event fires.
	TestsShell::SetNumExpectedWarnings(1);
	const String rml = R"(
<rml>
<head><title>Invalid Listener</title></head>
<body>
	<button id="bad" onclick="function (" />
</body>
</rml>
)";
	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	TestsShell::SetNumExpectedWarnings(0);
	REQUIRE(document);
	CHECK(lua_gettop(L) == stack_before);

	Element* button = document->GetElementById("bad");
	REQUIRE(button);
	button->DispatchEvent(EventId::Click, Dictionary());
	CHECK(lua_gettop(L) == stack_before);

	document->Close();
	context->Update();
	CHECK(lua_gettop(L) == stack_before);

	TestsShell::ShutdownShell();
	lua_close(L);
}

TEST_CASE("lua.event_listener.global_table_overwritten")
{
	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);
	Rml::Lua::Initialise(L);

	const int stack_before = lua_gettop(L);

	const String rml = R"(
<rml>
<head>
	<title>Listener Table</title>
	<script>
		inline_clicks = 0
		func_clicks = 0
		function attach_func_listener(el)
			el:AddEventListener('click', function()
				func_clicks = func_clicks + 1
			end)
		end
	</script>
</head>
<body>
	<button id="inline_btn" onclick="inline_clicks = inline_clicks + 1" />
	<button id="func_btn" />
</body>
</rml>
)";
	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);
	CHECK(Rml::Lua::Interpreter::DoString("attach_func_listener(rmlui.contexts[1].documents[1]:GetElementById('func_btn'))"));

	SUBCASE("cleared_to_nil")
	{
		CHECK(Rml::Lua::Interpreter::DoString("EVENTLISTENERFUNCTIONS = nil"));
	}
	SUBCASE("overwritten_with_non_table")
	{
		CHECK(Rml::Lua::Interpreter::DoString("EVENTLISTENERFUNCTIONS = 42"));
	}

	Element* inline_btn = document->GetElementById("inline_btn");
	Element* func_btn = document->GetElementById("func_btn");
	REQUIRE(inline_btn);
	REQUIRE(func_btn);

	inline_btn->DispatchEvent(EventId::Click, Dictionary());
	func_btn->DispatchEvent(EventId::Click, Dictionary());

	// Creating another inline listener after the global was cleared/overwritten should also work.
	document->SetInnerRML(document->GetInnerRML() + "<button id=\"late_btn\" onclick=\"inline_clicks = inline_clicks + 10\" />");
	Element* late_btn = document->GetElementById("late_btn");
	REQUIRE(late_btn);
	late_btn->DispatchEvent(EventId::Click, Dictionary());

	lua_getglobal(L, "inline_clicks");
	CHECK(lua_tointeger(L, -1) == 11);
	lua_pop(L, 1);

	lua_getglobal(L, "func_clicks");
	CHECK(lua_tointeger(L, -1) == 1);
	lua_pop(L, 1);

	document->Close();
	context->Update();
	CHECK(lua_gettop(L) == stack_before);

	TestsShell::ShutdownShell();
	lua_close(L);
}

TEST_CASE("lua.script_ptr.element_ownership_and_lifetime")
{
	Context* context = TestsShell::GetContext(false);
	REQUIRE(context);

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);
	Rml::Lua::Initialise(L);

	const String rml = R"RML(
<rml>
<head><title>ScriptPtr Lifecycle</title></head>
<body>
	<div id="box_a"><span id="existing">hello</span></div>
	<div id="box_b"></div>
	<img id="pic" />
	<progress id="prog" value="0.5" />
	<input id="inp" type="text" value="abc" />
</body>
</rml>
)RML";
	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);

	// 1. Owned element creation (CreateElement, Element.new, Clone) + GC without attachment + ownership transfer.
	REQUIRE(Rml::Lua::Interpreter::DoString(R"LUA(
		local doc = rmlui.contexts[1].documents[1]
		local box_a = doc:GetElementById('box_a')
		local box_b = doc:GetElementById('box_b')

		-- Unattached elements created from Lua should be usable immediately and GC cleanly.
		local temp1 = doc:CreateElement('div')
		temp1.id = 'temp1'
		assert(temp1.id == 'temp1')
		assert(rmlui:typeof(temp1) == 'Element')
		local temp2 = Element.new('span')
		temp2.inner_rml = 'detached'
		assert(temp2.inner_rml == 'detached')
		local cloned = box_a:Clone()
		assert(cloned.id == 'box_a')
		temp1 = nil
		temp2 = nil
		cloned = nil
		collectgarbage('collect')

		-- Ownership transfer: Lua -> C++ DOM (AppendChild) preserves unique Lua identity.
		local node = doc:CreateElement('div')
		node.id = 'moved_node'
		local appended = box_a:AppendChild(node)
		assert(node == appended)
		assert(node == doc:GetElementById('moved_node'))
		assert(node.parent_node == box_a)

		-- Direct reparenting via AppendChild (ReleaseFromParent) works seamlessly.
		local reparented = box_b:AppendChild(node)
		assert(reparented == node)
		assert(node.parent_node == box_b)

		-- RemoveChild transfers ownership back to Lua and returns the same unique userdata.
		local removed = box_b:RemoveChild(node)
		assert(removed == node)
		assert(node.parent_node == nil)
		assert(node.id == 'moved_node')

		-- InsertBefore & ReplaceChild round-trip ownership cleanly.
		local existing = doc:GetElementById('existing')
		local inserted = box_a:InsertBefore(node, existing)
		assert(inserted == node)
		assert(box_a.first_child == node)

		local replacement = doc:CreateElement('p')
		replacement.id = 'replacement'
		local old = box_a:ReplaceChild(replacement, node)
		assert(old == node)
		assert(old.parent_node == nil)
		assert(doc:GetElementById('replacement') == replacement)

		-- Unregistered C++ Element subclasses (ElementImage, ElementProgress) fall back cleanly to Element metatable.
		local pic = doc:GetElementById('pic')
		assert(pic ~= nil and pic.id == 'pic')
		local prog = doc:GetElementById('prog')
		assert(prog ~= nil and prog.id == 'prog')

		-- Registered derived Element subclass gets concrete metatable automatically & safe Element.As casts.
		local inp = doc:GetElementById('inp')
		assert(rmlui:typeof(inp) == 'ElementFormControlInput')
		assert(inp.value == 'abc')
		assert(Element.As.ElementFormControlInput(inp) == inp)
		assert(Element.As.ElementFormControlInput(box_a) == nil)

		-- Save references to an element and its proxies, then destroy the element from C++ DOM.
		dangling_el = doc:GetElementById('replacement')
		dangling_style = dangling_el.style
		dangling_attrs = dangling_el.attributes
		dangling_children = dangling_el.child_nodes

		-- Keep an owned unattached element in a global across Rml::Shutdown() -> lua_close().
		leaked_across_shutdown = doc:CreateElement('div')
		leaked_across_shutdown.id = 'survives_until_shutdown'
	)LUA"));

	// Invalid userdata passed to AppendChild / InsertBefore / ReplaceChild must not crash or corrupt memory.
	TestsShell::SetNumExpectedWarnings(3);
	REQUIRE(Rml::Lua::Interpreter::DoString(R"LUA(
		local doc = rmlui.contexts[1].documents[1]
		local box_a = doc:GetElementById('box_a')
		local vec = Vector2f.new(1, 2)
		assert(box_a:AppendChild(vec) == nil)
		assert(box_a:InsertBefore(vec, nil) == nil)
		assert(box_a:ReplaceChild(vec, box_a.first_child) == nil)
	)LUA"));
	TestsShell::SetNumExpectedWarnings(0);

	// Destroy the DOM subtree from C++ while Lua still holds references to element and its proxies.
	Element* box_a = document->GetElementById("box_a");
	REQUIRE(box_a);
	box_a->SetInnerRML("");

	// Accessing expired element & expired proxies must safely yield nil with zero UAF.
	REQUIRE(Rml::Lua::Interpreter::DoString(R"LUA(
		assert(dangling_el.id == nil)
		assert(dangling_el:GetAttribute('id') == nil)
		assert(dangling_style.width == nil)
		assert(dangling_attrs['id'] == nil)
		assert(dangling_children[1] == nil)
		collectgarbage('collect')
	)LUA"));

	document->Close();
	context->Update();

	// Shutdown RmlUi BEFORE closing external lua_State while Lua still holds owned 'leaked_across_shutdown'.
	TestsShell::ShutdownShell();
	lua_close(L);
}
