#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <RmlUi/Lua/IncludeLua.h>
#include <RmlUi/Lua/Interpreter.h>
#include <RmlUi/Lua/Lua.h>
#include <doctest.h>

using namespace Rml;

TEST_CASE("lua.data_model.mvc_tables_transforms_and_lifecycle")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	lua_State* L = luaL_newstate();
	REQUIRE(L);
	luaL_openlibs(L);
	Rml::Lua::Initialise(L);

	SUBCASE("Nested table writes, first-write dirtying, array append/shrink, nil deletion, #, pairs, ipairs, and .size")
	{
		static const String rml = R"rml(<rml><head>
			<title>Lua DataModel</title>
			<link type="text/rcss" href="/assets/rml.rcss"/>
			<style>body { font-family: LatoLatin; font-size: 14px; }</style>
			<script>
				model = rmlui.contexts[1]:OpenDataModel("mvc", {
					title = "Init",
					user = { name = "Alice", age = 30 },
					items = { "one", "two" },
					rows = {
						{ label = "A", score = 10 },
						{ label = "B", score = 20 },
					},
					shout = function(s, suffix)
						return string.upper(tostring(s)) .. tostring(suffix or "!")
					end,
					on_click = function(ev, delta)
						model.user.age = model.user.age + (delta or 1)
					end,
				})
			</script>
		</head><body>
			<div data-model="mvc">
				<span id="title">{{ title }}</span>
				<span id="uname">{{ user.name }}</span>
				<span id="uage">{{ user.age }}</span>
				<span id="count">{{ items.size }}</span>
				<span id="xf">{{ title | shout('?') }}</span>
				<ul id="list"><li data-for="it : items">{{ it }}</li></ul>
				<ul id="rows"><li data-for="r : rows">{{ r.label }}:{{ r.score }}</li></ul>
				<input id="inp" type="text" data-value="user.name"/>
				<button id="btn" data-event-click="on_click(5)">Inc</button>
			</div>
		</body></rml>)rml";

		ElementDocument* doc = context->LoadDocumentFromMemory(rml);
		REQUIRE(doc);
		doc->Show();
		context->Update();

		CHECK(doc->GetElementById("title")->GetInnerRML() == "Init");
		CHECK(doc->GetElementById("uname")->GetInnerRML() == "Alice");
		CHECK(doc->GetElementById("uage")->GetInnerRML() == "30");
		CHECK(doc->GetElementById("count")->GetInnerRML() == "2");
		CHECK(doc->GetElementById("xf")->GetInnerRML() == "INIT?");
		CHECK(doc->GetElementById("list")->GetNumChildren() == 3); // 2 items + data-for prototype

		// First write to an uncached nested field + array append must immediately dirty and update DOM.
		CHECK(Rml::Lua::Interpreter::DoString(R"(
			model.user.name = "Bob"
			model.items[#model.items + 1] = "three"
			assert(#model.items == 3)
			local seen = {}
			for i, v in ipairs(model.items) do seen[i] = v end
			assert(seen[1] == "one" and seen[2] == "two" and seen[3] == "three")
			-- Mutating nested table yielded by pairs() must dirty model too!
			for _, row in pairs(model.rows) do
				row.score = row.score + 5
			end
		)"));
		context->Update();

		CHECK(doc->GetElementById("uname")->GetInnerRML() == "Bob");
		CHECK(doc->GetElementById("count")->GetInnerRML() == "3");
		CHECK(doc->GetElementById("list")->GetNumChildren() == 4);
		CHECK(doc->GetElementById("rows")->GetChild(0)->GetInnerRML() == "A:15");
		CHECK(doc->GetElementById("rows")->GetChild(1)->GetInnerRML() == "B:25");

		// Popping an array element via nil assignment shrinks #items and removes DOM row.
		CHECK(Rml::Lua::Interpreter::DoString(R"(
			model.items[3] = nil
			assert(#model.items == 2)
		)"));
		context->Update();
		CHECK(doc->GetElementById("count")->GetInnerRML() == "2");
		CHECK(doc->GetElementById("list")->GetNumChildren() == 3);

		// Event callback bound on model works alongside transform function.
		doc->GetElementById("btn")->DispatchEvent(EventId::Click, Dictionary());
		context->Update();
		CHECK(doc->GetElementById("uage")->GetInnerRML() == "35");

		// Two-way C++ binding writeback synchronizes both proxy and underlying raw table (pairs).
		auto* inp = rmlui_dynamic_cast<ElementFormControlInput*>(doc->GetElementById("inp"));
		REQUIRE(inp);
		Dictionary change_params;
		change_params["value"] = String("Charlie");
		inp->DispatchEvent(EventId::Change, change_params);
		context->Update();
		CHECK(Rml::Lua::Interpreter::DoString(R"(
			assert(model.user.name == "Charlie")
			local found_name = nil
			for k, v in pairs(model.user) do
				if k == "name" then found_name = v end
			end
			assert(found_name == "Charlie")
		)"));

		// Closing data model makes stale proxies fail cleanly without UAF.
		CHECK(Rml::Lua::Interpreter::DoString(R"(
			local stale_items = model.items
			rmlui.contexts[1]:CloseDataModel("mvc")
			local ok1 = pcall(function() return model.title end)
			local ok2 = pcall(function() return stale_items[1] end)
			assert(not ok1 and not ok2)
		)"));

		doc->Close();
		context->Update();
	}

	SUBCASE("Separate contexts can open identically named data models without colliding, and reopening cleans up cleanly")
	{
		Context* ctx2 = Rml::CreateContext("second_lua_ctx", Vector2i(400, 300));
		REQUIRE(ctx2);

		CHECK(Rml::Lua::Interpreter::DoString(R"(
			local m1 = rmlui.contexts["main"]:OpenDataModel("shared_name", { v = "from_main" })
			local m2 = rmlui.contexts["second_lua_ctx"]:OpenDataModel("shared_name", { v = "from_second" })
			assert(m1.v == "from_main")
			assert(m2.v == "from_second")

			-- Reopening same model name on the same context replaces cleanly without leaking.
			local m1_new = rmlui.contexts["main"]:OpenDataModel("shared_name", { v = "reopened" })
			assert(m1_new.v == "reopened")
			local ok_old = pcall(function() return m1.v end)
			assert(not ok_old)
			assert(m2.v == "from_second")
		)"));

		// Destroying ctx2 triggers OnDataModelDestroy, cleanly detaching m2 while m1_new stays valid.
		Rml::RemoveContext("second_lua_ctx");
		CHECK(Rml::Lua::Interpreter::DoString(R"(
			rmlui.contexts["main"]:CloseDataModel("shared_name")
		)"));
	}

	Rml::Lua::Shutdown();
	TestsShell::ShutdownShell();
	lua_close(L);
}
