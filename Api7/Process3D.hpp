#pragma once

#include "../Include/Process3D.h"
#include "../Include/Kompas3D.h"
#include "Node.hpp"
#include "Node/Face.hpp"
#include "Node/Edge.hpp"
#include "Part.hpp"
#include "Panel.hpp"

class MateConstraintApi7 : public MateConstraint::MateConstraintImpl {
private:
	K7::IMateConstraint3DPtr mate;

	// Сопрягаются объекты модели (грань, плоскость, ось), т.е. definition узла
	K7::IModelObjectPtr ToModelObject(const Node& node) {
		NodeApi7* n = dynamic_cast<NodeApi7*>(node.node.get());
		return n ? ToApi7<K7::IModelObjectPtr>(n->def) : nullptr;
	}

public:
	MateConstraintApi7(K7::IMateConstraint3DPtr m) : mate(m) {}

	void SetDir(MateDir dir) override {
		mate->Alignment = (KConst3D::ksMateConstraintAlignmentEnum)dir;
	}
	void SetFixed(MateFixed fixed) override {
		mate->Fixed = (KConst3D::ksMateFixedTypeEnum)fixed;
	}
	void SetValue(double value) override {
		mate->ParamValue = value;
	}
	void SetFirst(const Node& node) override {
		if (K7::IModelObjectPtr obj = ToModelObject(node)) mate->BaseObject1 = obj;
	}
	void SetSecond(const Node& node) override {
		if (K7::IModelObjectPtr obj = ToModelObject(node)) mate->BaseObject2 = obj;
	}
};

class Process3DNotifyLoc : public ComEvent {
private:
	KProcess3D* proc;

	// КОМПАС отдаёт объект модели API7; переводим его в узел (грань или ребро)
	static std::unique_ptr<Node::NodeImpl> ToNodeImpl(IDispatch* definition) {
		K7::IModelObjectPtr model = definition;
		if (!model) return nullptr;
		switch (model->ModelObjectType) {
			case KConst3D::o3d_face:
				if (K5::ksFaceDefinitionPtr face = ToApi5<K5::ksFaceDefinitionPtr>(definition)) {
					return std::make_unique<FaceApi7>(face->GetEntity(), face);
				}
				break;
			case KConst3D::o3d_edge:
				if (K5::ksEdgeDefinitionPtr edge = ToApi5<K5::ksEdgeDefinitionPtr>(definition)) {
					return std::make_unique<EdgeApi7>(edge->GetEntity(), edge);
				}
				break;
			default:
				break;
		}
		return nullptr;
	}

	bool CallHandler(DISPPARAMS* pDispParams, VARIANT* pVarResult, bool placement) {
		VARIANT& obj = pDispParams->rgvarg[pDispParams->cArgs - 1];
		if (obj.vt != VT_DISPATCH) return false;
		std::unique_ptr<Node::NodeImpl> impl = ToNodeImpl(obj.pdispVal);
		if (!impl) return false;
		Node node(std::move(impl));
		bool res = placement ? proc->OnPlacement(std::move(node)) : proc->OnFilter(std::move(node));
		VariantInit(pVarResult);
		pVarResult->vt = VT_BOOL;
		pVarResult->boolVal = res;
		return res;
	}

public:
	Process3DNotifyLoc(KProcess3D* p) : ComEvent(K7::DIID_ksProcess3DNotify), proc(p) {}

	STDMETHODIMP Invoke(DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags,
	                    DISPPARAMS* pDispParams, VARIANT* pVarResult,
	                    EXCEPINFO* pExcepInfo, UINT* puArgErr) override {
		switch ((int)dispIdMember) {
			case KConst::ksProcess3DFilterObjects:
				if (proc) CallHandler(pDispParams, pVarResult, false);
				break;
			case KConst::ksProcess3DPlacementChanged:
				if (proc) CallHandler(pDispParams, pVarResult, true);
				break;
		}
		return S_OK;
	}
};

class Process3DApi7 : public KProcess3D::Process3DImpl {
private:
	K5::ksDocument3DPtr doc;
	K7::IProcess3DPtr proc3D;
	K7::IProcessParamPtr procParam;
	KProcess3D* owner = nullptr;
	Process3DNotifyLoc* procEvent = nullptr;
	PropertyManagerNotifyLoc* paramEvent = nullptr;
	K7::IExternalTessellationObjectPtr previewMesh;
	K7::IDocumentFramePtr previewFrame;
	bool previewVisible = false;

	K7::IDocumentFramePtr ActiveFrame() const {
		K7::IKompasDocumentPtr document = ToApi7<K7::IKompasDocumentPtr>(doc);
		K7::IDocumentFramesPtr frames = document ? document->DocumentFrames : nullptr;
		for (long i = 0; frames && i < frames->Count; ++i) {
			K7::IDocumentFramePtr frame = frames->GetItem(_variant_t(i));
			if (frame && frame->Active) return frame;
		}
		return nullptr;
	}

	template <typename T>
	static std::vector<T> ReadMeshArray(const _variant_t& value, VARTYPE type) {
		if (value.vt != (VT_ARRAY | type) || !value.parray || SafeArrayGetDim(value.parray) != 1)
			return {};
		LONG lo = 0, hi = -1;
		if (FAILED(SafeArrayGetLBound(value.parray, 1, &lo)) ||
		    FAILED(SafeArrayGetUBound(value.parray, 1, &hi)) || hi < lo) return {};
		std::vector<T> result(static_cast<std::size_t>(hi - lo) + 1);
		for (LONG i = lo; i <= hi; ++i) {
			if (FAILED(SafeArrayGetElement(value.parray, &i, &result[i - lo]))) return {};
		}
		return result;
	}

	template <typename T>
	static _variant_t MeshArray(const T* values, size_t count, VARTYPE type) {
		_variant_t array;
		SAFEARRAY* data = SafeArrayCreateVector(type, 0, static_cast<ULONG>(count));
		if (!data) return array;
		array.vt = VT_ARRAY | type;
		array.parray = data;
		T* target = nullptr;
		if (FAILED(SafeArrayAccessData(data, reinterpret_cast<void**>(&target)))) return _variant_t();
		std::copy_n(values, count, target);
		SafeArrayUnaccessData(data);
		return array;
	}

	void ClearPreview() {
		if (!previewMesh) return;
		VARIANT_BOOL deleted = VARIANT_FALSE;
		previewMesh->raw_Delete(&deleted);
		previewMesh = nullptr;
		if (previewVisible && previewFrame) previewFrame->raw_RefreshWindow();
		previewVisible = false;
		previewFrame = nullptr;
	}

	K7::IProcessPtr Process() {
		K7::IProcessPtr proc = proc3D;
		if (!proc) throw Kompas3DException("Не могу получить базовый процесс от 3D");
		return proc;
	}

public:
	Process3DApi7(K5::ksDocument3DPtr d, K7::IProcess3DPtr p) : doc(d), proc3D(p) {}

	~Process3DApi7() override {
		ClearPreview();
		if (paramEvent) {
			if (procParam) paramEvent->Unsubscribe(procParam);
			delete paramEvent;
		}
		if (procEvent) {
			if (proc3D) procEvent->Unsubscribe(proc3D);
			delete procEvent;
		}
		if (proc3D) {
			K7::IProcessPtr proc = proc3D;
			if (proc) proc->Stop();
		}
	}

	void SetOwner(KProcess3D* o) override {
		owner = o;
	}

	// Panel::PanelImpl
	bool Create(Panel* panelOwner, const std::string& caption) override {
		if (!ComEvent::kompas7) return false;
		Process()->Dynamic = true;
		procParam = ComEvent::kompas7->CreateProcessParam();
		if (!procParam) throw Kompas3DException("Can not create ProcessParam");
		procParam->AutoReduce = false;
		procParam->SpecToolbar = KConst::pnEnterEscHelp;
		if (!caption.empty()) procParam->Caption = Kompas3D::Utf8ToCp1251(caption).c_str();
		paramEvent = new PropertyManagerNotifyLoc(panelOwner);
		paramEvent->Subscribe(procParam);
		return true;
	}

	std::unique_ptr<Panel::TabImpl> AddTab(const std::string& name) override {
		K7::IPropertyTabsPtr tabs = procParam ? procParam->PropertyTabs : nullptr;
		if (!tabs) throw Kompas3DException("Can not get PropertyTabs of Process3D");
		K7::IPropertyTabPtr tab = tabs->Add(Kompas3D::Utf8ToCp1251(name).c_str());
		if (!tab) return nullptr;
		return std::make_unique<TabApi7>(tab);
	}

	// ProcessParam назначается процессу только после того, как в нём созданы все вкладки,
	// и лишь затем подписываются события процесса — такой порядок в примерах SDK
	void Finish() override {
		if (procParam) Process()->ProcessParam = procParam;
		procEvent = new Process3DNotifyLoc(owner);
		if (FAILED(procEvent->Subscribe(proc3D))) throw Kompas3DException("Не могу подписать события на процесс");
	}

	void Update() override {
		Process()->Update();
	}

	void Show(bool isShow) override {} // Панель процесса показывается через Run/Stop

	// KProcess3D::Process3DImpl
	bool Run(bool modal, bool postMessage) override {
		return Process()->Run(modal, postMessage);
	}

	bool Stop() override {
		return Process()->Stop();
	}

	bool SetPreviewModel(const Part& part) override {
		ClearPreview();
		const PartApi7* constPart = dynamic_cast<const PartApi7*>(part.part.get());
		if (!constPart || !constPart->part) return false;
		PartApi7 model(constPart->doc, constPart->part);

		std::vector<double> points, normals;
		std::vector<LONG> indices;
		for (Face& face : model.GetFaces()) {
			const auto* node = dynamic_cast<const NodeApi7*>(face.node.get());
			K7::IFacePtr sdkFace = node ? ToApi7<K7::IFacePtr>(node->def) : nullptr;
			K7::ITessellation7Ptr tessellation = sdkFace ? sdkFace->Tessellation : nullptr;
			if (!tessellation) continue;
			_variant_t framePoints, frameIndices, frameNormals;
			if (!tessellation->GetFacetPoints(&framePoints, &frameIndices, &frameNormals)) {
				if (!tessellation->RebuildTessellation() ||
				    !tessellation->GetFacetPoints(&framePoints, &frameIndices, &frameNormals)) continue;
			}
			const auto vertices = ReadMeshArray<double>(framePoints, VT_R8);
			const auto triangles = ReadMeshArray<LONG>(frameIndices, VT_I4);
			const auto directions = ReadMeshArray<double>(frameNormals, VT_R8);
			if (vertices.empty() || triangles.empty() || vertices.size() != directions.size()) continue;
			const LONG base = static_cast<LONG>(points.size() / 3);
			for (LONG index : triangles) indices.push_back(base + index);
			points.insert(points.end(), vertices.begin(), vertices.end());
			normals.insert(normals.end(), directions.begin(), directions.end());
		}
		if (indices.empty()) return false;
		K7::IKompasDocument3DPtr document = ToApi7<K7::IKompasDocument3DPtr>(doc);
		K7::IExternalTessellationManagerPtr manager = document;
		if (!manager) return false;
		previewMesh = manager->Add();
		if (!previewMesh) return false;
		previewMesh->NonPickable = VARIANT_TRUE;
		previewMesh->SetAdvancedColor(RGB(160, 170, 180), 0.5, 0.7, 0.25, 0.4, 0.15, 0.0);
		if (previewMesh->SetTessellation(MeshArray(points.data(), points.size(), VT_R8),
		                                MeshArray(indices.data(), indices.size(), VT_I4),
		                                MeshArray(normals.data(), normals.size(), VT_R8), _variant_t()))
			return true;
		ClearPreview();
		return false;
	}

	bool SetPreviewPlacement(const Part::Placement& p) override {
		if (!previewMesh) return false;
		K7::IDocumentFramePtr frame = ActiveFrame();
		if (!frame) return false;
		const double matrix[] = {
			p.x.x, p.x.y, p.x.z, 0,
			p.y.x, p.y.y, p.y.z, 0,
			p.z.x, p.z.y, p.z.z, 0,
			p.origin.x, p.origin.y, p.origin.z, 1
		};
		if (!previewMesh->SetPlaces(MeshArray(matrix, 16, VT_R8))) return false;
		if (!previewVisible || previewFrame != frame) {
			if (previewVisible && previewFrame) previewMesh->PutVisible(previewFrame, VARIANT_FALSE);
			previewMesh->PutVisible(frame, VARIANT_TRUE);
			previewFrame = frame;
			previewVisible = true;
		}
		frame->RefreshWindow();
		return true;
	}

	std::optional<KProcess3D::CursorRay> GetCursorRay() override {
		POINT cursor{};
		if (!::GetCursorPos(&cursor)) return std::nullopt;
		K7::IDocumentFramePtr frame = ActiveFrame();
		if (!frame) return std::nullopt;
		RECT area{};
		if (!frame->GetWorkAreaRect(&area.left, &area.top, &area.right, &area.bottom) ||
		    !::PtInRect(&area, cursor)) return std::nullopt;
		HWND window = reinterpret_cast<HWND>(static_cast<ULONG_PTR>(frame->GetHWND()));
		if (!::ScreenToClient(window, &cursor)) return std::nullopt;

		KProcess3D::CursorRay ray{};
		if (frame->GetPickRay(cursor.x, cursor.y, &ray.origin.x, &ray.origin.y, &ray.origin.z,
		                     &ray.direction.x, &ray.direction.y, &ray.direction.z)) return ray;
		return std::nullopt;
	}

	bool ToAssemblyCoordinates(const Node& object, Vertex::Point3D& point,
	                           Vertex::Point3D& direction) override {
		const NodeApi7* node = dynamic_cast<const NodeApi7*>(object.node.get());
		K7::IModelObjectPtr model = node ? ToApi7<K7::IModelObjectPtr>(node->def) : nullptr;
		K7::IPart7Ptr component = model ? model->Part : nullptr;
		K7::IKompasDocument3DPtr document = ToApi7<K7::IKompasDocument3DPtr>(doc);
		K7::IPart7Ptr top = document ? document->TopPart : nullptr;
		if (!component || !top) return false;
		if (top == component) return true;
		Vertex::Point3D tip{point.x + direction.x, point.y + direction.y, point.z + direction.z};
		if (!top->TransformPoint(&point.x, &point.y, &point.z, component) ||
		    !top->TransformPoint(&tip.x, &tip.y, &tip.z, component)) return false;
		direction = {tip.x - point.x, tip.y - point.y, tip.z - point.z};
		return true;
	}

	void SetPhantom(const Part& part) override {
		PartApi7* p7 = dynamic_cast<PartApi7*>(part.part.get());
		if (!p7 || !p7->part) return;
		K7::IPart7Ptr part7 = ToApi7<K7::IPart7Ptr>(p7->part);
		if (part7) {
			part7.AddRef(); //TODO: do remove?
			proc3D->PhantomObject = part7;
			// После смены фантома процесс теряет панель: она пустая, события кнопок не приходят
			if (procParam) Process()->ProcessParam = procParam;
		}
	}

	Part GetPhantom() override {
		if (!proc3D) return Part();
		K7::IModelObjectPtr phModel = proc3D->PhantomObject;
		if (phModel && phModel->ModelObjectType == KConst3D::o3d_part) {
			phModel.AddRef(); // TODO:
			K5::ksPartPtr part = ToApi5<K5::ksPartPtr>(phModel);
			if (part) return Part(std::make_unique<PartApi7>(doc, part));
		}
		return Part();
	}

	void SetCaption(const std::string& caption) override {
		K7::IProcessPtr proc = Process();
		if (procParam) {
			procParam->Caption = Kompas3D::Utf8ToCp1251(caption).c_str();
		} else {
			proc->Caption = Kompas3D::Utf8ToCp1251(caption).c_str(); //TODO: unused!
		}
	}

	std::unique_ptr<MateConstraint::MateConstraintImpl>
	AddMateConstraint(MateType type, MateDir dir, MateFixed fixed, double value) override {
		if (!proc3D) return nullptr;
		K7::IMateConstraints3DPtr mates = proc3D->MateConstraints;
		if (!mates) throw Kompas3DException("Не могу получить MateConstraints процесса");
		K7::IMateConstraint3DPtr mate = mates->Add((KConst3D::MateConstraintType)type);
		if (!mate) return nullptr;
		mate->Alignment = (KConst3D::ksMateConstraintAlignmentEnum)dir;
		mate->Fixed = (KConst3D::ksMateFixedTypeEnum)fixed;
		mate->ParamValue = value;
		return std::make_unique<MateConstraintApi7>(mate);
	}

	bool ClearMateConstraints() override {
		if (!proc3D) return false;
		K7::IMateConstraints3DPtr mates = proc3D->MateConstraints;
		if (!mates) return false;

		// Метод появился в v24. Вызов через IDispatch позволяет проверить его наличие в v23.
		wchar_t member[] = L"DeleteTemporaryMateConstraints";
		wchar_t* name = member;
		DISPID id;
		if (FAILED(mates->GetIDsOfNames(IID_NULL, &name, 1, LOCALE_USER_DEFAULT, &id))) return false;

		DISPPARAMS args{};
		_variant_t result;
		return SUCCEEDED(mates->Invoke(id, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD,
		                               &args, &result, nullptr, nullptr)) &&
		       result.vt == VT_BOOL && result.boolVal != VARIANT_FALSE;
	}
};
