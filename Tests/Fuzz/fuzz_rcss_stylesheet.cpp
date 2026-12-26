#include "FuzzCommon.h"
#include <cstddef>
#include <cstdint>

namespace {

constexpr const char* kFixtureRml = R"RML(
<rml>
<head><title>Fuzz RCSS</title></head>
<body>
	<div id="root" class="container active" data-state="on">
		<div class="row flex"><span class="a b">one</span><p id="p1">two</p></div>
		<ul class="list"><li>item1</li><li class="selected">item2</li><li>item3</li></ul>
		<input type="text" value="abc" />
		<progress value="0.5" max="1" />
	</div>
</body>
</rml>
)RML";

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	constexpr size_t kMaxInputSize = 32 * 1024;
	if (size > kMaxInputSize)
		return 0;

	Rml::Context* context = RmlFuzz::FuzzRmlEnv::Get().GetContext();
	Rml::String input(reinterpret_cast<const char*>(data), size);

	// 1. Parse arbitrary bytes as a full RCSS stylesheet and apply to a rich DOM tree.
	Rml::SharedPtr<Rml::StyleSheetContainer> sheet = Rml::Factory::InstanceStyleSheetString(input);

	Rml::ElementDocument* doc = context->LoadDocumentFromMemory(kFixtureRml);
	if (doc)
	{
		if (sheet)
			doc->SetStyleSheetContainer(sheet);

		doc->Show();
		context->Update();
		context->Render();

		// 2. Fuzz selector parsing directly via QuerySelectorAll on short inputs.
		if (size > 0 && size <= 512)
		{
			Rml::ElementList matches;
			doc->QuerySelectorAll(matches, input);
		}

		// 3. Fuzz inline property parsing with name:value split if ':' is present.
		if (size > 0 && size <= 1024)
		{
			const size_t colon = input.find(':');
			if (colon != Rml::String::npos && colon > 0 && colon + 1 < input.size())
			{
				Rml::Element* root = doc->GetElementById("root");
				if (root)
				{
					root->SetProperty(input.substr(0, colon), input.substr(colon + 1));
					context->Update();
				}
			}
		}

		doc->Close();
		context->Update();
	}

	context->UnloadAllDocuments();
	context->Update();
	return 0;
}
