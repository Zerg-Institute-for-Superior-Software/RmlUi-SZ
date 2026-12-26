#include "LuaDocumentElementInstancer.h"
#include "LuaDocument.h"

namespace Rml {
namespace Lua {

/// Instances an element given the tag name and attributes.
/// @param[in] parent The element the new element is destined to be parented to.
/// @param[in] tag The tag of the element to instance.
/// @param[in] attributes Dictionary of attributes.
ElementPtr LuaDocumentElementInstancer::InstanceElement(Element* /*parent*/, const String& tag, const XMLAttributes& /*attributes*/)
{
	++active_document_count;
	return ElementPtr(new LuaDocument(tag));
}
/// Releases an element instanced by this instancer.
/// @param[in] element The element to release.
void LuaDocumentElementInstancer::ReleaseElement(Element* element)
{
	if (active_document_count > 0)
		--active_document_count;
	delete element;
	if (delete_when_empty && active_document_count == 0)
		delete this;
}

} // namespace Lua
} // namespace Rml
