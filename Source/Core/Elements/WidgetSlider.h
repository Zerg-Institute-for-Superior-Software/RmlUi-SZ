#pragma once

#include "../../../Include/RmlUi/Core/EventListener.h"

namespace Rml {

class ElementFormControl;

/**
    A generic widget for incorporating sliding functionality into an element.
 */

class WidgetSlider final : public EventListener {
public:
	enum Orientation { VERTICAL, HORIZONTAL };

	WidgetSlider(ElementFormControl* parent);
	virtual ~WidgetSlider();

	/// Initialises the slider's hidden elements.
	bool Initialise();

	/// Updates the key repeats for the increment / decrement arrows.
	void Update();

	/// Updates the slider parts and cancels any active interaction when disabled.
	void OnDisabledChange();

	/// Sets the position of the bar.
	/// @param[in] bar_position The new position of the bar (0 representing the start of the track, 1 representing the end).
	void SetBarPosition(float bar_position);
	/// Returns the current position of the bar.
	/// @return The current position of the bar (0 representing the start of the track, 1 representing the end).
	float GetBarPosition();

	/// Sets the orientation of the slider.
	void SetOrientation(Orientation orientation);
	/// Returns the slider's orientation.
	Orientation GetOrientation() const;

	/// Sets the dimensions to the size of the slider.
	void GetDimensions(Vector2f& dimensions) const;

	/// Sets a new value on the slider, clamped to the min and max values, and rounded to the nearest increment.
	void SetValue(float value);
	/// Returns the current value of the slider.
	float GetValue() const;

	/// Sets the minimum value of the slider.
	void SetMinValue(float min_value);
	/// Sets the maximum value of the slider.
	void SetMaxValue(float max_value);
	/// Sets the slider's value increment.
	void SetStep(float step);
	/// Atomically updates any combination of min, max, step, and value attributes without intermediate clamping.
	void SetRangeParameters(bool has_min, float new_min, bool has_max, float new_max, bool has_step, float new_step, bool has_value,
		float target_value);

	/// Formats the slider's elements.
	void FormatElements();

private:
	/// Lays out and resizes the slider's internal elements.
	/// @param[in] containing_block The padded box containing the slider. This is used to resolve relative properties.
	/// @param[in] slider_length The total length, in pixels, of the slider widget.
	void FormatElements(Vector2f containing_block, float slider_length);
	/// Lays out and positions the bar element.
	void FormatBar();

	/// Lays out and positions the progress element.
	void FormatProgress();

	/// Returns the widget's parent element.
	Element* GetParent() const;

	/// Handles events coming through from the slider's components.
	void ProcessEvent(Event& event) override;

	/// Called when the slider's bar position is set or dragged.
	/// @param[in] bar_position The new position of the bar (0 representing the start of the track, 1 representing the end).
	void OnBarChange(float bar_position);
	/// Move one step in response to an arrow key or button.
	void StepLine(bool increment);

	/// Determine the normalized bar position given an absolute position coordinate.
	/// @param[in] absolute_position Absolute position along the axis determined by 'orientation'.
	/// @return The normalized bar position [0, 1]
	float AbsolutePositionToBarPosition(float absolute_position) const;

	void PositionBar();
	void ResizeProgress();

	// Clamp the new value and update the bar before notifying change listeners.
	void SetValueInternal(float new_value, bool force_submit_change_event = true);

	ElementFormControl* parent;

	Orientation orientation;

	// The background track element, across which the bar slides.
	Element* track;
	// The bar element. This is the element that is dragged across the trough.
	Element* bar;
	// Element that renders the progress area of the slider.
	Element* progress;
	// The two (optional) buttons for incrementing and decrementing the slider.
	Element* arrows[2];

	// A number from 0 to 1, indicating how far along the track the bar is.
	float bar_position;
	// If the bar is being dragged, this is the pixel offset from the start of the bar to where it was picked up.
	float bar_drag_anchor;
	bool dragging = false;

	// Only the primary mouse button can hold an arrow down.
	int pressed_arrow = -1;
	double next_repeat_time = 0;

	float value;
	float min_value;
	float max_value;

	float step;
};

} // namespace Rml
