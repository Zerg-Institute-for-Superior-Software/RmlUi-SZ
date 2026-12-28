#include "DataView.h"
#include "../../Include/RmlUi/Core/Element.h"
#include "../../Include/RmlUi/Core/Profiling.h"
#include <algorithm>

namespace Rml {

DataView::~DataView() {}

Element* DataView::GetElement() const
{
	Element* result = attached_element.get();
	if (!result)
		Log::Message(Log::LT_WARNING, "Could not retrieve element in view, was it destroyed?");
	return result;
}

int DataView::GetSortOrder() const
{
	return sort_order;
}

bool DataView::IsValid() const
{
	return static_cast<bool>(attached_element);
}

DataView::DataView(Element* element, int bias) : attached_element(element->GetObserverPtr()), sort_order(bias + 1000)
{
	RMLUI_ASSERT(bias >= -1000 && bias <= 999);

	if (element)
	{
		for (Element* parent = element->GetParentNode(); parent; parent = parent->GetParentNode())
			sort_order += 2000;
	}
}

DataViews::DataViews() {}

DataViews::~DataViews() {}

void DataViews::Add(DataViewPtr view)
{
	views_to_add.push_back(std::move(view));
}

void DataViews::OnElementRemove(Element* element)
{
	auto it = element_view_map.find(element);
	if (it != element_view_map.end())
	{
		if (it->second.first)
			views_to_remove.push_back(std::move(it->second.first));
		if (it->second.extra)
		{
			for (auto& extra_view : *it->second.extra)
				views_to_remove.push_back(std::move(extra_view));
		}
		element_view_map.erase(it);
	}

	if (!views_to_add.empty())
	{
		for (auto it_add = views_to_add.begin(); it_add != views_to_add.end();)
		{
			if (!*it_add || !(*it_add)->IsValid() || (*it_add)->GetElement() == element)
				it_add = views_to_add.erase(it_add);
			else
				++it_add;
		}
	}
}

bool DataViews::Update(DataModel& model, const DirtyVariables& dirty_variables)
{
	if (dirty_variables.empty() && views_to_add.empty() && views_to_remove.empty())
		return false;

	bool result = false;
	size_t num_dirty_variables_prev = 0;
	Vector<DataView*> deferred_post_children_views;

	struct PendingElementAttributes {
		ObserverPtr<Element> element;
		ElementAttributes attributes;
	};
	Vector<PendingElementAttributes> pending_attributes;

	// View updates may result in newly added views, or even new dirty variables. Thus, we do the
	// update recursively but with an upper limit. Without the loop, newly added views won't be
	// updated until the next Update() call.
	for (int i = 0; (i == 0 || !views_to_add.empty() || !deferred_post_children_views.empty() || num_dirty_variables_prev != dirty_variables.size()) &&
		 i < 10;
		 i++)
	{
		RMLUI_ZoneScopedN("DataViews::Update  Iteration");
		num_dirty_variables_prev = dirty_variables.size();

		Vector<DataView*> dirty_views;

		if (!deferred_post_children_views.empty())
		{
			dirty_views.insert(dirty_views.end(), deferred_post_children_views.begin(), deferred_post_children_views.end());
			deferred_post_children_views.clear();
		}

		if (!views_to_add.empty())
		{
			RMLUI_ZoneScopedN("DataViews::Update  Add views");
			dirty_views.reserve(dirty_views.size() + views_to_add.size());
			for (auto&& view : views_to_add)
			{
				if (!view || !view->IsValid())
					continue;
				Element* element = view->GetElement();
				if (!element)
					continue;

				DataView* view_ptr = view.get();
				dirty_views.push_back(view_ptr);
				for (const String& variable_name : view_ptr->GetVariableNameList())
				{
					ViewBucket& bucket = name_view_map[variable_name];
					if (bucket.views.empty() || bucket.views.back() != view_ptr)
					{
						bucket.views.push_back(view_ptr);
						bucket.sorted = false;
					}
				}

				ElementViewEntry& entry = element_view_map[element];
				if (!entry.first)
				{
					entry.first = std::move(view);
				}
				else
				{
					if (!entry.extra)
						entry.extra = MakeUnique<DataViewList>();
					entry.extra->push_back(std::move(view));
				}
			}
			views_to_add.clear();
		}

		// A single variable can reuse its update order while membership stays fixed.
		// Still snapshot the pointers before invoking any callbacks.
		ViewBucket* single_bucket = nullptr;
		for (const String& variable_name : dirty_variables)
		{
			auto it = name_view_map.find(variable_name);
			if (it == name_view_map.end())
				continue;
			ViewBucket& bucket = it->second;
			if (dirty_views.empty() && dirty_variables.size() == 1)
				single_bucket = &bucket;
			dirty_views.insert(dirty_views.end(), bucket.views.begin(), bucket.views.end());
		}

		if (dirty_views.size() > 1 && (!single_bucket || !single_bucket->sorted))
		{
			{
				RMLUI_ZoneScopedN("DataViews::Update  Remove duplicates");
				// Remove duplicate entries
				std::sort(dirty_views.begin(), dirty_views.end());
				auto it_remove = std::unique(dirty_views.begin(), dirty_views.end());
				dirty_views.erase(it_remove, dirty_views.end());
			}

			// Sort by post-children tier first, then by element depth in the document tree so structural views
			// (such as 'data-for') run before their generated children, and post-children views (such as '<select>'
			// value bindings) run after generated '<option>' children have updated.
			{
				RMLUI_ZoneScopedN("DataViews::Update  Sort by element depth");
				std::sort(dirty_views.begin(), dirty_views.end(), [](auto&& left, auto&& right) {
					if (left->IsPostChildren() != right->IsPostChildren())
						return !left->IsPostChildren();
					return left->GetSortOrder() < right->GetSortOrder();
				});
			}
			if (single_bucket)
			{
				single_bucket->views = dirty_views;
				single_bucket->sorted = true;
			}
		}

		int pending_depth = -1;
		auto flush_pending_attributes = [&]() {
			if (pending_attributes.empty())
				return;

			for (auto& entry : pending_attributes)
			{
				if (Element* el = entry.element.get())
				{
					if (entry.attributes.size() == 1)
					{
						auto it = entry.attributes.begin();
						el->SetAttribute(it->first, it->second);
					}
					else if (!entry.attributes.empty())
					{
						el->SetAttributes(entry.attributes);
					}
					result = true;
				}
			}
			pending_attributes.clear();
			pending_depth = -1;
		};

		for (DataView* view : dirty_views)
		{
			RMLUI_ASSERT(view);
			if (!view)
				continue;

			if (!view->IsValid())
				continue;

			const int view_depth = view->GetSortOrder() / 2000;
			if (!pending_attributes.empty() &&
				(view->IsPostChildren() || view_depth != pending_depth || view->RequiresPendingAttributeFlush()))
			{
				flush_pending_attributes();
			}

			if (view->IsPostChildren())
			{
				if (!views_to_add.empty() && i < 9)
				{
					// Defer until the next iteration so newly spawned child views (e.g. data-for <option>s) update first.
					deferred_post_children_views.push_back(view);
					continue;
				}

				RMLUI_ZoneScopedN("DataViews::Update  Update view");
				RMLUI_ZoneNameElement(view->GetElement());
				result |= view->Update(model);
				continue;
			}

			Element* attr_element = nullptr;
			String attr_name;
			String attr_value;
			const DataView::AttributeEvalResult eval = view->EvaluateAttributeUpdate(model, attr_element, attr_name, attr_value);
			if (eval == DataView::AttributeEvalResult::Changed)
			{
				PendingElementAttributes* target = nullptr;
				for (auto& entry : pending_attributes)
				{
					if (entry.element.get() == attr_element)
					{
						target = &entry;
						break;
					}
				}
				if (!target)
				{
					pending_attributes.push_back(PendingElementAttributes{attr_element->GetObserverPtr(), {}});
					target = &pending_attributes.back();
				}
				target->attributes[attr_name] = Variant(std::move(attr_value));
				pending_depth = view_depth;
				continue;
			}
			if (eval == DataView::AttributeEvalResult::Unchanged)
				continue;

			RMLUI_ZoneScopedN("DataViews::Update  Update view");
			RMLUI_ZoneNameElement(view->GetElement());
			result |= view->Update(model);
		}

		flush_pending_attributes();

		// Destroy views marked for destruction using O(1) membership lookup + contiguous bucket sweep.
		if (!views_to_remove.empty())
		{
			RMLUI_ZoneScopedN("DataViews::Update  Remove views");
			UnorderedSet<const DataView*> removed_views;
			removed_views.reserve(views_to_remove.size());
			SmallUnorderedSet<String> affected_names;

			for (const auto& view : views_to_remove)
			{
				if (!view)
					continue;
				removed_views.insert(view.get());
				for (const String& name : view->GetVariableNameList())
					affected_names.insert(name);
			}

			if (!deferred_post_children_views.empty())
			{
				deferred_post_children_views.erase(std::remove_if(deferred_post_children_views.begin(), deferred_post_children_views.end(),
													   [&removed_views](const DataView* v) { return removed_views.count(v) != 0; }),
					deferred_post_children_views.end());
			}

			for (const String& name : affected_names)
			{
				auto it = name_view_map.find(name);
				if (it != name_view_map.end())
				{
					it->second.sorted = false;
					Vector<DataView*>& bucket = it->second.views;
					bucket.erase(std::remove_if(bucket.begin(), bucket.end(),
									 [&removed_views](const DataView* v) { return removed_views.count(v) != 0; }),
						bucket.end());
				}
			}

			views_to_remove.clear();
		}
	}

	return result;
}

} // namespace Rml
