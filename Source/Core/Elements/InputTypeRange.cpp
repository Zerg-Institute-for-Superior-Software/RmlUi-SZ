#include "InputTypeRange.h"
#include "../../../Include/RmlUi/Core/ElementUtilities.h"
#include "../../../Include/RmlUi/Core/Elements/ElementFormControlInput.h"
#include "WidgetSlider.h"

namespace Rml {

InputTypeRange::InputTypeRange(ElementFormControlInput* element) : InputType(element)
{
	widget = new WidgetSlider(element);
	widget->Initialise();
}

InputTypeRange::~InputTypeRange()
{
	delete widget;
}

String InputTypeRange::GetValue() const
{
	return CreateString("%f", widget->GetValue());
}

void InputTypeRange::OnUpdate()
{
	widget->Update();
}

void InputTypeRange::OnResize()
{
	widget->FormatElements();
}

bool InputTypeRange::OnAttributeChange(const ElementAttributes& changed_attributes)
{
	bool dirty_layout = false;

	if (changed_attributes.find("disabled") != changed_attributes.end() || changed_attributes.find("type") != changed_attributes.end())
		widget->OnDisabledChange();

	auto it_orientation = changed_attributes.find("orientation");
	if (it_orientation != changed_attributes.end())
	{
		bool is_vertical = (it_orientation->second.Get<String>() == "vertical");
		widget->SetOrientation(is_vertical ? WidgetSlider::VERTICAL : WidgetSlider::HORIZONTAL);
		dirty_layout = true;
	}

	auto it_step = changed_attributes.find("step");
	auto it_min = changed_attributes.find("min");
	auto it_max = changed_attributes.find("max");
	auto it_value = changed_attributes.find("value");

	const bool has_step = (it_step != changed_attributes.end());
	const bool has_min = (it_min != changed_attributes.end());
	const bool has_max = (it_max != changed_attributes.end());
	const bool has_value = (it_value != changed_attributes.end());

	if (has_step || has_min || has_max || has_value)
	{
		widget->SetRangeParameters(has_min, has_min ? it_min->second.Get(0.0f) : 0.0f, has_max, has_max ? it_max->second.Get(100.f) : 100.f, has_step,
			has_step ? it_step->second.Get(1.0f) : 1.0f, has_value, has_value ? it_value->second.Get(0.0f) : 0.0f);
	}

	return !dirty_layout;
}

void InputTypeRange::ProcessDefaultAction(Event& /*event*/) {}

bool InputTypeRange::GetIntrinsicDimensions(Vector2f& dimensions, float& /*ratio*/)
{
	widget->GetDimensions(dimensions);
	dimensions *= ElementUtilities::GetDensityIndependentPixelRatio(element);
	return true;
}

} // namespace Rml
