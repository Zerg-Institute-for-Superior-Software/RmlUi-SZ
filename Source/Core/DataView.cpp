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

	// View updates may result in newly added views, or even new dirty variables. Thus, we do the
	// update recursively but with an upper limit. Without the loop, newly added views won't be
	// updated until the next Update() call.
	for (int i = 0; (i == 0 || !views_to_add.empty() || num_dirty_variables_prev != dirty_variables.size()) && i < 10; i++)
	{
		RMLUI_ZoneScopedN("DataViews::Update  Iteration");
		num_dirty_variables_prev = dirty_variables.size();

		Vector<DataView*> dirty_views;

		if (!views_to_add.empty())
		{
			RMLUI_ZoneScopedN("DataViews::Update  Add views");
			dirty_views.reserve(views_to_add.size());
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
					Vector<DataView*>& bucket = name_view_map[variable_name];
					if (bucket.empty() || bucket.back() != view_ptr)
						bucket.push_back(view_ptr);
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

		for (const String& variable_name : dirty_variables)
		{
			auto it = name_view_map.find(variable_name);
			if (it != name_view_map.end())
				dirty_views.insert(dirty_views.end(), it->second.begin(), it->second.end());
		}

		if (dirty_views.size() > 1)
		{
			{
				RMLUI_ZoneScopedN("DataViews::Update  Remove duplicates");
				// Remove duplicate entries
				std::sort(dirty_views.begin(), dirty_views.end());
				auto it_remove = std::unique(dirty_views.begin(), dirty_views.end());
				dirty_views.erase(it_remove, dirty_views.end());
			}

			// Sort by the element's depth in the document tree so that any structural changes due to a changed variable are reflected in the
			// element's children. Eg. the 'data-for' view will remove children if any of its data variable array size is reduced.
			{
				RMLUI_ZoneScopedN("DataViews::Update  Sort by element depth");
				std::sort(dirty_views.begin(), dirty_views.end(), [](auto&& left, auto&& right) { return left->GetSortOrder() < right->GetSortOrder(); });
			}
		}

		for (DataView* view : dirty_views)
		{
			RMLUI_ASSERT(view);
			if (!view)
				continue;

			if (view->IsValid())
			{
				RMLUI_ZoneScopedN("DataViews::Update  Update view");
				RMLUI_ZoneNameElement(view->GetElement());
				result |= view->Update(model);
			}
		}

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

			for (const String& name : affected_names)
			{
				auto it = name_view_map.find(name);
				if (it != name_view_map.end())
				{
					Vector<DataView*>& bucket = it->second;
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
