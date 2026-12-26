#include "FuzzCommon.h"
#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	constexpr size_t kMaxInputSize = 32 * 1024;
	if (size > kMaxInputSize)
		return 0;

	Rml::Context* context = RmlFuzz::FuzzRmlEnv::Get().GetContext();
	Rml::String input(reinterpret_cast<const char*>(data), size);

	// 1. Parse raw input directly as a full RML document.
	if (Rml::ElementDocument* doc = context->LoadDocumentFromMemory(input))
	{
		doc->Show();
		context->Update();
		context->Render();
		doc->Close();
		context->Update();
	}

	// 2. Parse input inside a valid RML body envelope and exercise SetInnerRML.
	Rml::String wrapped = "<rml><head><style>body{width:800px;height:600px;}</style></head><body>";
	wrapped += input;
	wrapped += "</body></rml>";

	if (Rml::ElementDocument* doc = context->LoadDocumentFromMemory(wrapped))
	{
		doc->Show();
		context->Update();
		context->Render();
		doc->SetInnerRML(input);
		context->Update();
		doc->Close();
		context->Update();
	}

	context->UnloadAllDocuments();
	context->Update();
	return 0;
}
