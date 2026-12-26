#include "FuzzCommon.h"
#include <cstddef>
#include <cstdint>

namespace {

struct FuzzStruct {
	int value = 7;
	Rml::String label = "fuzz";
};

struct FuzzDataModelState {
	int count = 42;
	float ratio = 0.5f;
	bool flag = true;
	Rml::String name = "rmlui";
	Rml::Vector<int> items = {1, 2, 3};
	FuzzStruct obj;
	Rml::DataModelHandle handle;

	static FuzzDataModelState& Get(Rml::Context* context)
	{
		static FuzzDataModelState state(context);
		return state;
	}

private:
	explicit FuzzDataModelState(Rml::Context* context)
	{
		Rml::DataModelConstructor ctor = context->CreateDataModel("fuzz_model");
		if (!ctor)
			std::abort();

		if (auto s = ctor.RegisterStruct<FuzzStruct>())
		{
			s.RegisterMember("value", &FuzzStruct::value);
			s.RegisterMember("label", &FuzzStruct::label);
		}
		ctor.RegisterArray<Rml::Vector<int>>();
		ctor.Bind("count", &count);
		ctor.Bind("ratio", &ratio);
		ctor.Bind("flag", &flag);
		ctor.Bind("name", &name);
		ctor.Bind("items", &items);
		ctor.Bind("obj", &obj);
		ctor.RegisterTransformFunc("double_it", [](const Rml::VariantList& args) -> Rml::Variant {
			if (args.empty())
				return Rml::Variant(0);
			return Rml::Variant(args[0].Get<int>() * 2);
		});
		ctor.BindEventCallback("ping", [this](Rml::DataModelHandle h, Rml::Event& /*ev*/, const Rml::VariantList& /*args*/) {
			++count;
			h.DirtyVariable("count");
		});
		handle = ctor.GetModelHandle();
	}
};

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	constexpr size_t kMaxInputSize = 4 * 1024;
	if (size > kMaxInputSize)
		return 0;

	Rml::Context* context = RmlFuzz::FuzzRmlEnv::Get().GetContext();
	FuzzDataModelState& model = FuzzDataModelState::Get(context);

	// Encode quotes/angle brackets so the fuzz payload stays inside data-binding attributes
	// while preserving arbitrary expression operators, pipes, identifiers, literals, and UTF-8.
	Rml::String expr;
	expr.reserve(size);
	for (size_t i = 0; i < size; ++i)
	{
		const char c = static_cast<char>(data[i]);
		if (c == '"' || c == '<' || c == '>' || c == '&' || c == '\0')
			expr.push_back(' ');
		else
			expr.push_back(c);
	}

	Rml::String rml = "<rml><head><title>FuzzExpr</title></head><body data-model=\"fuzz_model\">";
	rml += "<div id=\"t\" data-if=\"";
	rml += expr;
	rml += "\" data-class-on=\"";
	rml += expr;
	rml += "\" data-attr-title=\"";
	rml += expr;
	rml += "\" data-event-click=\"";
	rml += expr;
	rml += "\">{{";
	rml += expr;
	rml += "}}</div></body></rml>";

	if (Rml::ElementDocument* doc = context->LoadDocumentFromMemory(rml))
	{
		doc->Show();
		context->Update();

		if (Rml::Element* target = doc->GetElementById("t"))
			target->DispatchEvent(Rml::EventId::Click, Rml::Dictionary());

		model.count = (model.count + 1) & 0xFF;
		model.flag = !model.flag;
		model.handle.DirtyAllVariables();
		context->Update();

		doc->Close();
		context->Update();
	}

	context->UnloadAllDocuments();
	context->Update();
	return 0;
}
