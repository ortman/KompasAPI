#pragma once

#include "../../Include/Node/NodeMacro.h"
#include "../Node.hpp"
#include <cstring>
#include <limits>

class NodeMacroApi7 : public NodeApi7, public NodeMacro::NodeMacroImpl {
	static _variant_t MakeByteArray(ULONG size) {
		_variant_t result;
		if (SAFEARRAY* array = SafeArrayCreateVector(VT_UI1, 0, size)) {
			result.vt = VT_ARRAY | VT_UI1;
			result.parray = array;
		}
		return result;
	}

public:
	NodeMacroApi7(K5::ksEntityPtr e, IDispatchPtr d) : NodeApi7(e, d) {}
	void Show(bool show) override {
		K5::ksMacro3DDefinitionPtr d = def;
		d->StaffVisible = show;
	}
	void Add(const Node& n) override {
		K5::ksMacro3DDefinitionPtr d = def;
		NodeApi7* n7 = dynamic_cast<NodeApi7*>(n.node.get());
		if (n7) {
			K5::ksEntityPtr nodeEntity = n7->entity;
			d->Add(nodeEntity);
		}
	}
	std::vector<Node> GetNodes() override {
		std::vector<Node> nodes;
		K5::ksMacro3DDefinitionPtr d = def;
		if (!d) return nodes;
		K5::ksFeatureCollectionPtr subFeatures = d->FeatureCollection();
		if (!subFeatures) return nodes;
		int count = subFeatures->GetCount();
		for (int i = 0; i < count; ++i) {
			K5::ksFeaturePtr feature = subFeatures->GetByIndex(i);
			if (K5::ksEntityPtr e = feature->GetObject()) {
				nodes.push_back(Node(EntityToNode(e, e->type)));
			}
		}
		return nodes;
	}
	bool SetUserParam(const void* param, size_t size, int cmd,
	                  std::string_view libName, std::string_view fileName) override {
		K5::ksMacro3DDefinitionPtr d = def;
		if (!d || !ComEvent::kompas5 || !param || !size || size > (std::numeric_limits<ULONG>::max)()) {
			return false;
		}
		K5::ksUserParamPtr params = ComEvent::kompas5->GetParamStruct(KConst::ko_UserParam);
		if (!params || !params->Init()) return false;

		_variant_t bytes = MakeByteArray(static_cast<ULONG>(size));
		if (bytes.vt == VT_EMPTY || !bytes.parray->pvData) return false;
		std::memcpy(bytes.parray->pvData, param, size);

		if (!libName.empty()) params->libName = Utf8ToBstr(std::string(libName));
		if (!fileName.empty()) params->fileName = Utf8ToBstr(std::string(fileName));
		params->number = cmd;
		params->UserParams = bytes;
		return d->SetUserParam(params) != VARIANT_FALSE;
	}

	bool GetUserParam(void* param, size_t size) override {
		K5::ksMacro3DDefinitionPtr d = def;
		if (!d || !ComEvent::kompas5 || !param || !size) return false;

		const long storedSize = d->GetUserParamSize();
		if (storedSize <= 0 || static_cast<size_t>(storedSize) > size) return false;

		K5::ksUserParamPtr params = ComEvent::kompas5->GetParamStruct(KConst::ko_UserParam);
		if (!params || !params->Init()) return false;
		_variant_t buffer = MakeByteArray(static_cast<ULONG>(storedSize));
		if (buffer.vt == VT_EMPTY) return false;
		params->UserParams = buffer;
		if (!d->GetUserParam(params)) return false;

		const _variant_t bytes = params->UserParams;
		if (bytes.vt != (VT_ARRAY | VT_UI1) || !bytes.parray || SafeArrayGetDim(bytes.parray) != 1 ||
		    !bytes.parray->pvData || bytes.parray->rgsabound[0].cElements != static_cast<ULONG>(storedSize)) {
			return false;
		}
		std::memcpy(param, bytes.parray->pvData, static_cast<size_t>(storedSize));
		return true;
	}
};
