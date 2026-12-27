#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementFormControlSelect.h>
#include <RmlUi/Core/EventListener.h>
#include <doctest.h>

using namespace Rml;

static const String basic_doc_rml = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<link type="text/rcss" href="/assets/invader.rcss"/>
</head>
<body/>
</rml>
)";

static const String data_model_doc_rml_pre = R"(
<rml>
<head>
	<title>Test</title>
	<link type="text/template" href="/assets/window.rml"/>
	<style>
		body.window
		{
			top: 100px;
			left: 200px;
			width: 600px;
			height: 450px;
		}
	</style>
</head>
<body template="window">
<div data-model="select-test" id="select_wrap">
)";
static const String data_model_doc_rml_post = R"(
</div>
</body>
</rml>
)";

static String GetSelectValueRml(ElementFormControlSelect* select_element)
{
	for (int child_index = 0; child_index < select_element->GetNumChildren(true); child_index++)
	{
		Element* child = select_element->GetChild(child_index);
		if (child->GetTagName() == "selectvalue")
			return child->GetInnerRML();
	}

	return String();
}

TEST_CASE("form.select.value")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	struct Test {
		const String rml;
		const String expected_value;
		const String expected_value_rml;
	};

	Test tests[] = {
		{
			R"(
			<select>
				<option>A</option>
				<option>B</option>
				<option>C</option>
				<option>D</option>
			</select>
			)",
			"", "A"},

		{
			R"(
			<select>
				<option value="a">A</option>
				<option>B</option>
				<option>C</option>
				<option>D</option>
			</select>
			)",
			"a", "A"},

		{
			R"(
			<select value="z">
				<option>A</option>
				<option>B</option>
				<option>C</option>
				<option>D</option>
			</select>
			)",
			"", "A"},

		{
			R"(
			<select value="c">
				<option value="a">A</option>
				<option value="b">B</option>
				<option value="c">C</option>
				<option value="d">D</option>
			</select>
			)",
			"c", "C"},

		{
			R"(
			<select value="c">
				<option value="a">A</option>
				<option value="b">B</option>
				<option value="c">C</option>
				<option value="d" selected>D</option>
			</select>
			)",
			"d", "D"},

		{
			R"(
			<select value="c">
				<option value="a" selected>A</option>
				<option value="b">B</option>
				<option value="c">C</option>
				<option value="d">D</option>
			</select>
			)",
			"a", "A"},

		{
			R"(
			<select value="c">
				<option value="a" selected>A</option>
				<option value="b">B</option>
				<option value="c">C</option>
				<option value="d" selected>D</option>
			</select>
			)",
			"d", "D"},

		{
			R"(
			<select>
				<option value="a">A</option>
				<option value="b">B</option>
				<option value="c" selected>C</option>
				<option value="d">D</option>
			</select>
			)",
			"c", "C"},
	};

	ElementDocument* document = context->LoadDocumentFromMemory(basic_doc_rml);
	REQUIRE(document);

	document->Show();
	context->Update();
	context->Render();

	int i = 0;
	for (const Test& test : tests)
	{
		document->SetInnerRML(test.rml);
		context->Update();

		REQUIRE(document->GetNumChildren() == 1);

		ElementFormControlSelect* select_element = rmlui_dynamic_cast<ElementFormControlSelect*>(document->GetFirstChild());
		REQUIRE(select_element);

		const String value = select_element->GetValue();
		const String selectvalue_rml = GetSelectValueRml(select_element);

		CHECK_MESSAGE(value == test.expected_value, "Document " << i);
		CHECK_MESSAGE(selectvalue_rml == test.expected_value_rml, "Document " << i);

		i++;
	}

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.select.data_binding")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	struct Test {
		const String rml;
		const String expected_value;
		const String expected_value_rml;
	};

	int selected_index = 2;
	String selected_value = "b";
	Vector<String> values = {"a", "b", "c", "d"};

	Test tests[] = {
		{
			R"(
			<select data-value="selected_index">
				<option value="0">A</option>
				<option value="1">B</option>
				<option value="2">C</option>
				<option value="3">D</option>
			</select>
			)",
			"2", "C"},

		{
			R"(
			<select data-value="selected_value">
				<option value="a">A</option>
				<option value="b">B</option>
				<option value="c">C</option>
				<option value="d">D</option>
			</select>
			)",
			"b", "B"},

		{
			R"(
			<select>
				<option value="a" data-attrif-selected="selected_value == 'a'">A</option>
				<option value="b" data-attrif-selected="selected_value == 'b'">B</option>
				<option value="c" data-attrif-selected="selected_value == 'c'">C</option>
				<option value="d" data-attrif-selected="selected_value == 'd'">D</option>
			</select>
			)",
			"b", "B"},

		{
			R"(
			<select>
				 <option data-for="s : subjects" data-attr-value="s" data-attrif-selected="s == selected_value">{{ s | to_upper }}</option>
			</select>
			)",
			"b", "B"},

		{
			R"(
			<select>
				 <option data-for="s : subjects" data-attr-value="it_index" data-attrif-selected="it_index == selected_index">{{ s | to_upper }}</option>
			</select>
			)",
			"2", "C"},

		{
			R"(
			<select data-value="selected_value">
				 <option data-for="s : subjects" data-attr-value="s">{{ s | to_upper }}</option>
			</select>
			)",
			"b", "B"},

		{
			R"(
			<select data-value="selected_index">
				 <option data-for="s : subjects" data-attr-value="it_index">{{ s | to_upper }}</option>
			</select>
			)",
			"2", "C"},

		{
			R"(
			<select data-value="selected_index">
				 <option data-for="s : subjects" data-attr-value="it_index"><p data-rml="s | to_upper"></p></option>
			</select>
			)",
			"2", "<p data-rml=\"s | to_upper\">C</p>"},
	};

	DataModelConstructor constructor = context->CreateDataModel("select-test");
	constructor.RegisterArray<Vector<String>>();

	constructor.Bind("selected_index", &selected_index);
	constructor.Bind("selected_value", &selected_value);
	constructor.Bind("subjects", &values);

	int i = 0;
	for (const Test& test : tests)
	{
		const String document_rml = data_model_doc_rml_pre + test.rml + data_model_doc_rml_post;

		ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
		REQUIRE(document);

		document->Show();

		TestsShell::RenderLoop();

		Element* wrapper_element = document->GetElementById("select_wrap");
		REQUIRE(wrapper_element);
		REQUIRE(wrapper_element->GetNumChildren() == 1);

		ElementFormControlSelect* select_element = rmlui_dynamic_cast<ElementFormControlSelect*>(wrapper_element->GetFirstChild());
		REQUIRE(select_element);

		const String value = select_element->GetValue();
		const String selectvalue_rml = GetSelectValueRml(select_element);

		CHECK_MESSAGE(value == test.expected_value, "Document " << i);
		CHECK_MESSAGE(selectvalue_rml == test.expected_value_rml, "Document " << i);

		i++;
		document->Close();
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("form.select.data-for")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	struct Test {
		const String rml;
		const String expected_value;
		const String expected_value_rml;
	};

	String selected_value = "b";
	Vector<String> values = {"a", "b", "c", "d"};

	DataModelConstructor constructor = context->CreateDataModel("select-test");
	constructor.RegisterArray<Vector<String>>();

	constructor.Bind("selected_value", &selected_value);
	constructor.Bind("subjects", &values);

	DataModelHandle handle = constructor.GetModelHandle();

	{
		const String select_rml = R"(
			<select data-value="selected_value">
				 <option data-for="s : subjects" data-attr-value="s">{{ s | to_upper }}</option>
			</select>
		)";

		const String document_rml = data_model_doc_rml_pre + select_rml + data_model_doc_rml_post;

		ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
		REQUIRE(document);

		document->Show();

		Element* wrapper_element = document->GetElementById("select_wrap");
		REQUIRE(wrapper_element);
		REQUIRE(wrapper_element->GetNumChildren() == 1);

		ElementFormControlSelect* select_element = rmlui_dynamic_cast<ElementFormControlSelect*>(wrapper_element->GetFirstChild());
		REQUIRE(select_element);

		{
			// TestsShell::RenderLoop();

			const String value = select_element->GetValue();
			const int selected_index = select_element->GetSelection();
			const String selectvalue_rml = GetSelectValueRml(select_element);

			CHECK(value == "b");
			CHECK(selected_index == 1);
			CHECK(selectvalue_rml == "B");
		}

		{
			selected_value = "d";
			handle.DirtyVariable("selected_value");
			context->Update();
			// TestsShell::RenderLoop();

			const String value = select_element->GetValue();
			const int selected_index = select_element->GetSelection();
			const String selectvalue_rml = GetSelectValueRml(select_element);

			CHECK(value == "d");
			CHECK(selected_index == 3);
			CHECK(selectvalue_rml == "D");
		}

		{
			select_element->SetValue("a");
			context->Update();
			TestsShell::RenderLoop();

			const String value = select_element->GetValue();
			const int selected_index = select_element->GetSelection();
			const String selectvalue_rml = GetSelectValueRml(select_element);

			CHECK(selected_value == "a");
			CHECK(value == "a");
			CHECK(selected_index == 0);
			CHECK(selectvalue_rml == "A");
		}

		{
			select_element->SetSelection(1);
			context->Update();
			TestsShell::RenderLoop();

			const String value = select_element->GetValue();
			const int selected_index = select_element->GetSelection();
			const String selectvalue_rml = GetSelectValueRml(select_element);

			CHECK(selected_value == "b");
			CHECK(value == "b");
			CHECK(selected_index == 1);
			CHECK(selectvalue_rml == "B");
		}

		{
			// Values: a c b d
			std::swap(values[1], values[2]);
			handle.DirtyVariable("subjects");
			context->Update();
			TestsShell::RenderLoop();

			const String value = select_element->GetValue();
			const int selected_index = select_element->GetSelection();
			const String selectvalue_rml = GetSelectValueRml(select_element);

			CHECK(value == "b");
			CHECK(selected_index == 2);
			CHECK(selectvalue_rml == "B");
		}

		{
			// Values: c b d
			values.erase(values.begin());
			handle.DirtyVariable("subjects");
			context->Update();
			TestsShell::RenderLoop();

			const String value = select_element->GetValue();
			const int selected_index = select_element->GetSelection();
			const String selectvalue_rml = GetSelectValueRml(select_element);

			CHECK(value == "b");
			CHECK(selected_index == 1);
			CHECK(selectvalue_rml == "B");
		}

		document->Close();
	}

	TestsShell::ShutdownShell();
}

static const String event_doc_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<link type="text/rcss" href="/assets/invader.rcss"/>
</head>
<body>
    <select id="sel">
        <option selected>Cube</option>
        <option>Cone</option>
        <option value="c">Cylinder</option>
        <option value="d">Sphere</option>
    </select>
</body>
</rml>
)";

static void ClickAt(Context* context, int x, int y)
{
	context->Update();
	context->Render();
	context->ProcessMouseMove(x, y, 0);
	context->Update();
	context->Render();
	context->ProcessMouseButtonDown(0, 0);
	context->ProcessMouseButtonUp(0, 0);
	context->Update();
	context->Render();
}

TEST_CASE("form.select.event.change")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(event_doc_rml);
	REQUIRE(document);

	document->Show();

	struct SelectionEventListener : public Rml::EventListener {
		void ProcessEvent(Rml::Event& ev) override
		{
			num_events_processed += 1;
			value = ev.GetParameter<Rml::String>("value", "*empty*");
		}
		int num_events_processed = 0;
		String value;
	};
	auto listener = MakeUnique<SelectionEventListener>();
	document->GetElementById("sel")->AddEventListener(Rml::EventId::Change, listener.get());

	ClickAt(context, 100, 20); // Open select
	ClickAt(context, 100, 40); // Click option 'Cube'
	CHECK(listener->num_events_processed == 0);

	ClickAt(context, 100, 20); // Open select
	ClickAt(context, 100, 63); // Click option 'Cone'
	CHECK(listener->num_events_processed == 1);
	CHECK(listener->value == "");

	ClickAt(context, 100, 20); // Open select again
	ClickAt(context, 100, 85); // Click option 'Cylinder'
	CHECK(listener->num_events_processed == 2);
	CHECK(listener->value == "c");

	ClickAt(context, 100, 20);             // Open select again
	context->ProcessMouseMove(100, 85, 0); // Hover option 'Cylinder'
	context->Update();
	context->Render();
	context->ProcessKeyDown(Rml::Input::KI_DOWN, 0);
	context->Update();
	context->Render();
	CHECK(listener->num_events_processed == 3);
	CHECK(listener->value == "d");
	context->ProcessKeyDown(Rml::Input::KI_DOWN, 0);
	context->Update();
	context->Render();
	CHECK(listener->num_events_processed == 3);

	document->Close();

	TestsShell::ShutdownShell();
}

TEST_CASE("form.select.programmatic_changes")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);
	ElementDocument* document = context->LoadDocumentFromMemory(event_doc_rml);
	REQUIRE(document);
	document->Show();
	auto* select = rmlui_dynamic_cast<ElementFormControlSelect*>(document->GetElementById("sel"));
	REQUIRE(select);

	struct ChangeListener : EventListener {
		Vector<String> values;
		enum class Action { None, Redirect, InsertAndRedirect, Remove } action = Action::None;

		void ProcessEvent(Event& event) override
		{
			values.push_back(event.GetParameter<String>("value", ""));
			auto* control = static_cast<ElementFormControlSelect*>(event.GetCurrentElement());
			if (action == Action::Redirect && values.back() == "c")
				control->SetValue("d");
			else if (action == Action::InsertAndRedirect && values.back() == "c")
			{
				control->Add("Extra", "extra", 0);
				control->SetValue("d");
			}
			else if (action == Action::Remove && values.back() == "c")
				control->Remove(control->GetSelection());
		}
	} listener;
	select->AddEventListener(EventId::Change, &listener);

	SUBCASE("Setting a value updates the option and dispatches one change")
	{
		select->SetValue("c");
		CHECK(select->GetSelection() == 2);
		REQUIRE(listener.values.size() == 1);
		CHECK(listener.values[0] == "c");
	}

	SUBCASE("A change listener can immediately select a different value")
	{
		listener.action = ChangeListener::Action::Redirect;
		select->SetSelection(2);
		CHECK(select->GetSelection() == 3);
		CHECK(select->GetValue() == "d");
		context->Update();
		CHECK(GetSelectValueRml(select) == "Sphere");
		REQUIRE(listener.values.size() == 2);
		CHECK(listener.values[0] == "c");
		CHECK(listener.values[1] == "d");
	}

	SUBCASE("Inserting an option from a click listener does not select the clicked option twice")
	{
		listener.action = ChangeListener::Action::InsertAndRedirect;
		select->ShowSelectBox();
		select->GetOption(2)->Click();
		context->Update();
		CHECK_FALSE(select->IsSelectBoxVisible());
		CHECK(select->GetSelection() == 4);
		CHECK(select->GetValue() == "d");
		CHECK(GetSelectValueRml(select) == "Sphere");
		REQUIRE(listener.values.size() == 2);
		CHECK(listener.values[0] == "c");
		CHECK(listener.values[1] == "d");
	}

	SUBCASE("Removing the fallback during change schedules another selection update")
	{
		select->RemoveAll();
		select->Add("Cylinder", "c");
		select->Add("Sphere", "d");
		listener.action = ChangeListener::Action::Remove;
		context->Update();
		context->Update();
		CHECK(select->GetNumOptions() == 1);
		CHECK(select->GetSelection() == 0);
		CHECK(select->GetValue() == "d");
		CHECK(GetSelectValueRml(select) == "Sphere");
	}

	select->RemoveEventListener(EventId::Change, &listener);
	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.select.cancel")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);
	ElementDocument* document = context->LoadDocumentFromMemory(event_doc_rml);
	REQUIRE(document);
	document->Show();
	auto* select = rmlui_dynamic_cast<ElementFormControlSelect*>(document->GetElementById("sel"));
	REQUIRE(select);

	SUBCASE("Cancelling an empty-valued option restores an explicitly cleared selection")
	{
		select->SetSelection(-1);
		select->ShowSelectBox();
		select->SetSelection(1);
		select->Add("Extra", "extra");
		select->CancelSelectBox();
		context->Update();
		CHECK(select->GetSelection() == -1);
		CHECK(select->GetValue().empty());
		CHECK(GetSelectValueRml(select).empty());
	}

	SUBCASE("Distinct options can have the same empty value")
	{
		select->SetSelection(1);
		select->ShowSelectBox();
		select->SetSelection(0);
		select->CancelSelectBox();
		context->Update();
		CHECK(select->GetSelection() == 1);
		CHECK(GetSelectValueRml(select) == "Cone");
	}

	SUBCASE("Inserting an option while open preserves the original option's identity")
	{
		select->SetSelection(2);
		select->ShowSelectBox();
		select->Add("Another cylinder", "c", 0);
		select->SetValue("d");
		select->CancelSelectBox();
		context->Update();
		CHECK(select->GetSelection() == 3);
		CHECK(GetSelectValueRml(select) == "Cylinder");
	}

	SUBCASE("A replacement option can match the removed option's original value")
	{
		select->SetSelection(2);
		select->ShowSelectBox();
		select->SetValue("d");
		select->Remove(2);
		select->Add("Replacement", "c");
		select->CancelSelectBox();
		context->Update();
		CHECK(select->GetSelection() == 3);
		CHECK(GetSelectValueRml(select) == "Replacement");
	}

	CHECK_FALSE(select->IsSelectBoxVisible());
	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.select.disabled")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);
	ElementDocument* document = context->LoadDocumentFromMemory(event_doc_rml);
	REQUIRE(document);
	document->Show();
	auto* select = rmlui_dynamic_cast<ElementFormControlSelect*>(document->GetElementById("sel"));
	REQUIRE(select);

	select->Focus();
	select->ShowSelectBox();
	select->SetDisabled(true);
	CHECK_FALSE(select->IsSelectBoxVisible());
	select->ShowSelectBox();
	CHECK_FALSE(select->IsSelectBoxVisible());

	int checked_children = 0;
	for (int i = 0; i < select->GetNumChildren(true); ++i)
	{
		Element* child = select->GetChild(i);
		if (child->GetTagName() == "selectvalue" || child->GetTagName() == "selectarrow")
		{
			CHECK(child->IsPseudoClassSet("disabled"));
			CHECK_FALSE(child->IsPseudoClassSet("focus"));
			++checked_children;
		}
	}
	CHECK(checked_children == 2);

	select->SetDisabled(false);
	for (int i = 0; i < select->GetNumChildren(true); ++i)
		CHECK_FALSE(select->GetChild(i)->IsPseudoClassSet("disabled"));
	select->ShowSelectBox();
	CHECK(select->IsSelectBoxVisible());
	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("ElementFormControlSelect.data_for_initial_value_and_hidden_options")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	SUBCASE("data-for inside select populates options before data-attr-value and handles empty list (#511)")
	{
		struct Item {
			String id;
			String label;
		};
		Vector<Item> items = {{"a", "Alpha"}, {"b", "Beta"}, {"c", "Gamma"}};
		String selected = "b";
		int invalid_selection_events = 0;

		DataModelConstructor constructor = context->CreateDataModel("select_for_model");
		REQUIRE(constructor);
		if (auto item_handle = constructor.RegisterStruct<Item>())
		{
			item_handle.RegisterMember("id", &Item::id);
			item_handle.RegisterMember("label", &Item::label);
		}
		constructor.RegisterArray<Vector<Item>>();
		constructor.Bind("items", &items);
		constructor.Bind("selected", &selected);
		constructor.BindEventCallback("on_change", [&](DataModelHandle, Event& ev, const VariantList&) {
			if (auto* sel = rmlui_dynamic_cast<ElementFormControlSelect*>(ev.GetCurrentElement()))
			{
				if (sel->GetSelection() < 0)
					invalid_selection_events++;
			}
		});
		DataModelHandle handle = constructor.GetModelHandle();

		static const String rml = R"(<rml><head><link type="text/rcss" href="/assets/rml.rcss"/></head><body>
			<div data-model="select_for_model">
				<select id="sel" data-attr-value="selected" data-event-change="on_change">
					<option data-for="it : items" data-attr-value="it.id">{{ it.label }}</option>
				</select>
			</div>
		</body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(rml);
		REQUIRE(doc);
		doc->Show();
		context->Update();

		auto* sel = rmlui_dynamic_cast<ElementFormControlSelect*>(doc->GetElementById("sel"));
		REQUIRE(sel);
		CHECK(sel->GetValue() == "b");
		CHECK(sel->GetSelection() == 1);
		CHECK(invalid_selection_events == 0);

		// Emptying the array must not select the hidden <option data-for> prototype element.
		items.clear();
		handle.DirtyVariable("items");
		context->Update();
		CHECK(sel->GetSelection() == -1);

		doc->Close();
		context->RemoveDataModel("select_for_model");
	}

	SUBCASE("option honors inline style='display: none', RCSS display rules, and data-if (#801)")
	{
		bool show_cond = false;
		DataModelConstructor constructor = context->CreateDataModel("select_hide_model");
		REQUIRE(constructor);
		constructor.Bind("show_cond", &show_cond);
		DataModelHandle handle = constructor.GetModelHandle();

		static const String rml = R"(<rml><head>
			<link type="text/rcss" href="/assets/rml.rcss"/>
			<style>
				option.css_hidden { display: none; }
			</style>
		</head><body>
			<div data-model="select_hide_model">
				<select id="sel">
					<option id="opt_inline" value="inline" style="display: none;">Inline Hidden</option>
					<option id="opt_css" value="css" class="css_hidden">CSS Hidden</option>
					<option id="opt_if" value="if" data-if="show_cond">Conditional</option>
					<option id="opt_vis" value="vis">Visible</option>
				</select>
			</div>
		</body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(rml);
		REQUIRE(doc);
		doc->Show();
		context->Update();

		auto* sel = rmlui_dynamic_cast<ElementFormControlSelect*>(doc->GetElementById("sel"));
		REQUIRE(sel);
		REQUIRE(sel->GetNumOptions() == 4);

		Element* opt_inline = sel->GetOption(0);
		Element* opt_css = sel->GetOption(1);
		Element* opt_if = sel->GetOption(2);
		Element* opt_vis = sel->GetOption(3);

		CHECK(opt_inline->GetDisplay() == Style::Display::None);
		CHECK(opt_css->GetDisplay() == Style::Display::None);
		CHECK(opt_if->GetDisplay() == Style::Display::None);
		CHECK(opt_vis->GetDisplay() == Style::Display::Block);
		// Default fallback selection should prefer the first visible option over hidden leading options.
		CHECK(sel->GetValue() == "vis");

		// Toggling data-if restores default display: block cleanly and hides again on false.
		show_cond = true;
		handle.DirtyVariable("show_cond");
		context->Update();
		CHECK(opt_if->GetDisplay() == Style::Display::Block);

		show_cond = false;
		handle.DirtyVariable("show_cond");
		context->Update();
		CHECK(opt_if->GetDisplay() == Style::Display::None);

		doc->Close();
		context->RemoveDataModel("select_hide_model");
	}

	TestsShell::ShutdownShell();
}
