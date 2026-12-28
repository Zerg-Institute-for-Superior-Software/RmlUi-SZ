#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Elements/ElementForm.h>
#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <RmlUi/Core/EventListener.h>
#include <doctest.h>

using namespace Rml;

TEST_CASE("form.submit.parameters")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document =
		context->LoadDocumentFromMemory(R"(<rml><body><form id="form"><input type="text" name="action" value="field"/></form></body></rml>)");
	REQUIRE(document);
	auto* form = rmlui_dynamic_cast<ElementForm*>(document->GetElementById("form"));
	REQUIRE(form);

	struct SubmitListener : EventListener {
		Dictionary values;
		void ProcessEvent(Event& event) override { values = event.GetParameters(); }
	} listener;

	form->AddEventListener(EventId::Submit, &listener);
	form->Submit("", "save");
	CHECK(Get<String>(listener.values, "submit", "") == "save");
	CHECK(Get<String>(listener.values, "action", "") == "field");

	form->Submit("action", "save");
	CHECK(GetIf(listener.values, "submit") == nullptr);
	CHECK(Get<String>(listener.values, "action", "") == "save, field");
	form->RemoveEventListener(EventId::Submit, &listener);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.input.text.no_font")
{
	// Missing font style causes intrinsic width of 'input.text' to be set to zero pixels. Ensure we handle this gracefully without assertions.
	const String document_rml = R"(<rml>
	<head>
		<link type="text/rcss" href="/assets/rml.rcss" />
		<style>
			body {
				color: white;
				width: 300dp;
				height: 225dp;
			}
			input.text {
				border: 1px #000000;
				padding: 5dp 36dp 5dp 12dp;
				background: #fff;
				border-radius: 8dp;
			}
		</style>
	</head>

	<body>
		<input type="text"/>
	</body>
</rml>)";

	Context* context = TestsShell::GetContext();

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	document->Show();
	context->Update();
	context->Render();

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.input.password")
{
	const String document_rml = R"(<rml>
	<head>
		<link type="text/rcss" href="/assets/rml.rcss" />
		<style>
			body {
				font-family: LatoLatin;
				font-size: 16dp;
				color: white;
				width: 300dp;
				height: 225dp;
			}
		</style>
	</head>

	<body>
		<input type="password" id="password" value="aé€"/>
	</body>
</rml>)";

	Context* context = TestsShell::GetContext();

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	document->Show();
	context->Update();
	context->Render();

	auto input = rmlui_dynamic_cast<ElementFormControlInput*>(document->GetElementById("password"));
	REQUIRE(input);
	input->Focus();
	context->Update();

	// Each character of the value is displayed as one bullet, no matter how many bytes it takes up.
	String selected_text;
	input->SetSelectionRange(0, 3);
	input->GetSelection(nullptr, nullptr, &selected_text);
	CHECK(selected_text == "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2");

	// Text is inserted at the cursor, between the characters of the value.
	input->SetSelectionRange(1, 1);
	context->ProcessTextInput("ü");
	CHECK(input->GetValue() == "aüé€");

	int selection_start = -1, selection_end = -1;
	input->GetSelection(&selection_start, &selection_end, nullptr);
	CHECK(selection_start == 2);
	CHECK(selection_end == 2);

	// A selection deletes the characters of the value it covers.
	input->SetSelectionRange(2, 3);
	context->ProcessKeyDown(Input::KI_BACK, 0);
	CHECK(input->GetValue() == "aü€");

	context->ProcessKeyDown(Input::KI_END, 0);
	context->ProcessKeyDown(Input::KI_BACK, 0);
	CHECK(input->GetValue() == "aü");

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.input.text.long_placeholder_mouse_click")
{
	const String document_rml = R"(<rml>
        <head>
                <link type="text/rcss" href="/assets/rml.rcss" />
                <style>
                        body {
                                width: 700dp;
                                height: 225dp;
                                margin: 0;
                        }
                        input[type="text"] {
                                font-family: LatoLatin;
                                display: block;
                                width: 600dp;
                                height: 40dp;
                                border: 1px #000000;
                                padding: 5dp;
                        }
                </style>
        </head>
        <body>
                <input type="text" placeholder="123456789-123456789-123456789-12345" />
        </body>
</rml>)";

	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	document->Show();
	context->Update();
	context->Render();

	context->ProcessMouseMove(500, 20, 0);
	context->Update();
	context->ProcessMouseButtonDown(0, 0);
	context->Update();
	context->ProcessMouseButtonUp(0, 0);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.input.password.maxlength")
{
	const String document_rml = R"(<rml>
	<head>
		<link type="text/rcss" href="/assets/rml.rcss" />
		<style>
			body {
				font-family: LatoLatin;
				font-size: 16dp;
				color: white;
				width: 300dp;
				height: 225dp;
			}
		</style>
	</head>

	<body>
		<input type="password" id="password" value="aé€x"/>
	</body>
</rml>)";

	Context* context = TestsShell::GetContext();

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	document->Show();
	context->Update();
	context->Render();

	auto input = rmlui_dynamic_cast<ElementFormControlInput*>(document->GetElementById("password"));
	REQUIRE(input);

	// Lowering the maximum length below the length of the value truncates the value itself, rather than replacing it
	// with the displayed mask characters.
	input->SetAttribute("maxlength", 3);
	context->Update();
	CHECK(input->GetValue() == "aé€");

	input->SetAttribute("maxlength", 1);
	context->Update();
	CHECK(input->GetValue() == "a");

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("form.input.range.dynamic_min_max_data_value")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	float min_val = 2.f;
	float max_val = 10.f;
	float cur_val = 6.f;

	DataModelConstructor constructor = context->CreateDataModel("range_model");
	REQUIRE(constructor);
	constructor.Bind("min_val", &min_val);
	constructor.Bind("max_val", &max_val);
	constructor.Bind("cur_val", &cur_val);
	DataModelHandle handle = constructor.GetModelHandle();

	static const String rml = R"(<rml><head>
		<link type="text/rcss" href="/assets/rml.rcss"/>
		<style>
			body { width: 400px; height: 200px; }
			input.range { width: 200px; height: 16px; }
		</style>
	</head><body>
		<div data-model="range_model">
			<input id="rng" type="range" data-value="cur_val" data-attr-min="min_val" data-attr-max="max_val"/>
		</div>
	</body></rml>)";

	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);
	document->Show();
	context->Update();

	auto* range = rmlui_dynamic_cast<ElementFormControlInput*>(document->GetElementById("rng"));
	REQUIRE(range);
	// Initial data-value must not be clobbered to min_val (2.0) when dynamic min/max are bound alongside data-value (#806).
	CHECK(cur_val == doctest::Approx(6.f));
	CHECK(range->GetAttribute("value", 0.f) == doctest::Approx(6.f));

	// Simultaneous runtime shift to a disjoint range [20, 40] with cur_val = 30 must apply atomically.
	min_val = 20.f;
	max_val = 40.f;
	cur_val = 30.f;
	handle.DirtyAllVariables();
	context->Update();
	CHECK(cur_val == doctest::Approx(30.f));
	CHECK(range->GetAttribute("value", 0.f) == doctest::Approx(30.f));

	// Out-of-range value is still clamped cleanly into [min_val, max_val].
	cur_val = 5.f;
	handle.DirtyVariable("cur_val");
	context->Update();
	CHECK(cur_val == doctest::Approx(20.f));
	CHECK(range->GetAttribute("value", 0.f) == doctest::Approx(20.f));

	// Direct batched SetAttributes on a range input updates min/max/value atomically.
	ElementAttributes batch;
	batch["min"] = -10.f;
	batch["max"] = 10.f;
	batch["value"] = 0.f;
	range->SetAttributes(batch);
	CHECK(range->GetAttribute("value", -99.f) == doctest::Approx(0.f));

	document->Close();
	context->RemoveDataModel("range_model");
	TestsShell::ShutdownShell();
}

TEST_CASE("form.input.range.interaction_lifetime")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);
	auto* clock = TestsShell::GetTestsSystemInterface();
	clock->SetManualTime(0);
	ElementDocument* document = context->LoadDocumentFromMemory(R"(
		<rml><head><link type="text/rcss" href="/assets/rml.rcss"/>
		<style>input { font-family: LatoLatin; width: 200px; height: 16px; } sliderbar { width: 10px; }</style></head>
		<body><input id="range" type="range" value="10" disabled/></body></rml>)");
	REQUIRE(document);
	document->Show();
	context->Update();

	auto* range = rmlui_dynamic_cast<ElementFormControlInput*>(document->GetElementById("range"));
	REQUIRE(range);
	auto find_child = [](Element* parent, const String& tag) -> Element* {
		for (int i = 0; i < parent->GetNumChildren(true); ++i)
		{
			if (parent->GetChild(i)->GetTagName() == tag)
				return parent->GetChild(i);
		}
		return nullptr;
	};
	Element* bar = find_child(range, "sliderbar");
	Element* track = find_child(range, "slidertrack");
	Element* increment = find_child(range, "sliderarrowinc");
	Element* decrement = find_child(range, "sliderarrowdec");
	REQUIRE(track);
	Element* progress = find_child(track, "sliderprogress");
	for (Element* part : {bar, track, progress, increment, decrement})
	{
		REQUIRE(part);
		CHECK(part->IsPseudoClassSet("disabled"));
	}
	range->SetDisabled(false);
	for (Element* part : {bar, track, progress, increment, decrement})
		CHECK_FALSE(part->IsPseudoClassSet("disabled"));
	context->Update();

	Dictionary mouse;
	mouse["button"] = 0;
	SUBCASE("Disabling cancels a drag and clears thumb focus")
	{
		REQUIRE(range->Focus());
		bar->DispatchEvent(EventId::Dragstart, {});
		CHECK(bar->IsPseudoClassSet("active"));
		CHECK(bar->IsPseudoClassSet("focus"));
		range->SetDisabled(true);
		CHECK_FALSE(bar->IsPseudoClassSet("active"));
		CHECK_FALSE(bar->IsPseudoClassSet("focus"));
		for (Element* part : {bar, track, progress, increment, decrement})
			CHECK(part->IsPseudoClassSet("disabled"));
		range->SetDisabled(false);
		mouse["mouse_x"] = 250;
		bar->DispatchEvent(EventId::Drag, mouse);
		CHECK(range->GetAttribute("value", 0) == 10);
		bar->DispatchEvent(EventId::Dragstart, {});
		bar->DispatchEvent(EventId::Drag, mouse);
		CHECK(range->GetAttribute("value", 0) == 100);
		bar->DispatchEvent(EventId::Dragend, mouse);
	}

	SUBCASE("Releasing an arrow while disabled does not resume the old press")
	{
		increment->DispatchEvent(EventId::Mousedown, mouse);
		CHECK(range->GetAttribute("value", 0) == 11);
		range->SetDisabled(true);
		increment->DispatchEvent(EventId::Mouseup, mouse);
		clock->SetManualTime(1.0);
		context->Update();
		CHECK(range->GetAttribute("value", 0) == 11);
		range->SetDisabled(false);
		clock->SetManualTime(2.0);
		context->Update();
		CHECK(range->GetAttribute("value", 0) == 11);

		decrement->DispatchEvent(EventId::Mousedown, mouse);
		clock->SetManualTime(2.51);
		context->Update();
		CHECK(range->GetAttribute("value", 0) == 9);
		decrement->DispatchEvent(EventId::Mouseup, mouse);
		clock->SetManualTime(3.0);
		context->Update();
		CHECK(range->GetAttribute("value", 0) == 9);
	}

	SUBCASE("A change callback can disable a repeating arrow after a delayed update")
	{
		struct DisableOnChange : EventListener {
			void ProcessEvent(Event& event) override
			{
				CHECK(event.GetParameter("value", -1.f) == 12.f);
				event.GetCurrentElement()->SetAttribute("disabled", "");
			}
		} listener;
		increment->DispatchEvent(EventId::Mousedown, mouse);
		range->AddEventListener(EventId::Change, &listener);
		clock->SetManualTime(2.0);
		context->Update();
		REQUIRE(range->IsDisabled());
		CHECK(range->GetAttribute("value", 0) == 12);
		range->RemoveEventListener(EventId::Change, &listener);
		clock->SetManualTime(3.0);
		context->Update();
		CHECK(range->GetAttribute("value", 0) == 12);
	}

	SUBCASE("A repeated step can replace the range with a text input")
	{
		struct ReplaceOnChange : EventListener {
			void ProcessEvent(Event& event) override
			{
				Element* input = event.GetCurrentElement();
				input->SetAttribute("type", "text");
				input->SetAttribute("value", "edited");
			}
		} listener;
		increment->DispatchEvent(EventId::Mousedown, mouse);
		range->AddEventListener(EventId::Change, &listener);
		clock->SetManualTime(0.51);
		context->Update();
		range->RemoveEventListener(EventId::Change, &listener);
		CHECK(range->GetAttribute("type", String()) == "text");
		CHECK(range->GetValue() == "edited");
		clock->SetManualTime(1.0);
		context->Update();
		CHECK(range->GetValue() == "edited");
	}

	document->Close();
	TestsShell::ShutdownShell();
}
