#ifndef _ComTest_Document3D_h_
#define _ComTest_Document3D_h_

#include <array>
#include <concepts>
#include <optional>
#include <string>
#include <memory>

#include "Node.h"
#include "Part.h"
#include "SaveVersion.h"
#include "KompasEvent.h"
#include "Node/NodeMacro.h"
#include "Process3D.h"

#define SETTINGS_LINEAR_MAX 1.0
#define SETTINGS_LINEAR_MIN 0.001
#define SETTINGS_ANGLE_MAX  90.0
#define SETTINGS_ANGLE_MIN  0.1
#define SETTINGS_RIDGE_MIN  0.01
#define SETTINGS_RIDGE_MAX  100.0

class DocumentFileNotifyLoc;
class Doc3D {
public:
	struct Format {
		enum Value {
			ACIS = 1,
			PARASOLID = 2,
			STEP = 3,
			IGES = 4,
			VRLM = 5,
			STL  = 6,
			JT   = 8,
			STEP_AP203 = 203,
			STEP_AP214 = 214,
			STEP_AP242 = 242
		};
		
		Value value;
		
		Format() : value(STL) {}
		
		constexpr Format(Value v) : value(v) {}
		
		constexpr operator int() const { return value; }
		
		constexpr friend bool operator==(Format lhs, Format rhs) noexcept {
	        return lhs.value == rhs.value;
	    }
	    
		constexpr const char* Ext() const {
			switch (value) {
				case STL : return ".stl";
				case STEP_AP203:
				case STEP_AP214:
				case STEP_AP242:
				case STEP: return ".step";
				case VRLM: return ".vrlm";
				case IGES: return ".igs";
				case ACIS: return ".sat";
				case PARASOLID: return ".x_t";
				case JT  : return ".jt";
				default  : return "";
			}
		}

		Format(const std::string& v) : value(STL) {
			if (v == "STEP") value = STEP;
			else if (v == "VRLM") value = VRLM;
			else if (v == "IGES") value = IGES;
			else if (v == "ACIS") value = ACIS;
			else if (v == "JT")   value = JT;
			else if (v == "PARASOLID")  value = PARASOLID;
			else if (v == "STEP_AP203") value = STEP_AP203;
			else if (v == "STEP_AP214") value = STEP_AP214;
			else if (v == "STEP_AP242") value = STEP_AP242;
		}

		constexpr const char* Name() const {
			switch (value) {
				case STL : return "STL";
				case STEP: return "STEP";
				case VRLM: return "VRLM";
				case IGES: return "IGES";
				case ACIS: return "ACIS";
				case JT  : return "JT";
				case PARASOLID : return "PARASOLID";
				case STEP_AP203: return "STEP_AP203";
				case STEP_AP214: return "STEP_AP214";
				case STEP_AP242: return "STEP_AP242";
				default  : return "";
			}
		}
	};
	
	enum Unit {
		SM = 0,
		MM = 1,
		DM = 2,
		M = 3,
		Document = 4
	};
	
	// Ориентация для снимка: значения ksViewProjectionType
	enum View {
		ViewCurrent = -1,
		ViewFront = 1,
		ViewRear = 2,
		ViewTop = 3,
		ViewBottom = 4,
		ViewLeft = 5,
		ViewRight = 6,
		ViewIsometric = 7,
		ViewDimetric = 8
	};

	struct ImageParams {
		View view = ViewCurrent;   // ориентация модели перед снимком
		bool zoomAll = true;       // показать всю модель
		int dpi = 96;              // разрешение растра
		bool hideConstruction = true;   // скрыть плоскости, оси и эскизы на время снимка
	};

	// Исполнение модели. Индексы — порядок КОМПАСа (базовое исполнение бывает не первым)
	struct Embodiment {
		int index = 0;
		std::string marking;   // обозначение: у базового — полное («АБВГ.123456.001»), у прочих — номер («-01»)
		bool current = false;
		bool base = false;     // верхнее (базовое) исполнение
		int parent = -1;       // индекс родителя; -1 — у базового
		int children = 0;
	};

	struct AssemblyMate {
		struct Object {
			std::string name;
			std::string part;
			int type;
		};
		long index;   // номер в коллекции, с 1
		std::string name;
		MateType type;
		std::optional<Object> first, second;
		std::optional<double> value;   // расстояние (мм) или угол (градусы)
	};

	struct ExportParams {
		Format format;
		bool objBody;
		bool objSurface;
		Unit units;
		bool formatBIN;
		bool isLinear;
		double linearVal;
		bool isAngle;
		double angleVal;
		bool isRidge;
		double ridgeVal;
	};
	
private:
	//IUnknown* pDoc;
	//DocumentFileNotifyLoc *comEvent = nullptr;
	std::unique_ptr<KProcess3D> proc3D;

public:
	class Doc3DImpl {
	public:
		virtual std::string GetPath() { return std::string(); }
		virtual bool IsPart() { return true; }
		virtual bool IsModified() { return false; }
		virtual std::vector<std::pair<int, std::string>> GetProjections() { return {}; }
		virtual std::optional<std::array<double, 16>> GetProjectionMatrix(const std::string& name) { return std::nullopt; }
		virtual bool SetProjection(const std::string& name, const std::array<double, 16>& matrix) { return false; }
		virtual bool Save() { return false; }
		virtual bool SaveAsNative(const std::string& path) { return false; }
		virtual bool SaveAsVersion(const std::string& path, SaveVersion version) { return false; }
		virtual bool Rebuild() { return false; }
		virtual bool SaveImage(const ImageParams& params, const std::string& path) { return false; }
		virtual std::vector<Part> GetComponents() { return {}; }
		virtual bool DeleteComponent(const Part& component) { return false; }
		virtual std::vector<AssemblyMate> GetMates() { return {}; }
		virtual bool DeleteMate(long index) { return false; }
		virtual bool SaveAs(const ExportParams& params, const std::string& path) { return false; }
		virtual Part GetTopPart() { return Part(); }
		virtual std::unique_ptr<Node::NodeImpl> GetEditMacroObject() { return nullptr; }
		virtual bool Reopen() { return false; }
		virtual void Close() {}
		virtual int GetEmbodimentsCount() { return 0; }
		virtual std::string GetEmbodimentName(int i) { return std::string(); }
		virtual Part GetEmbodiment(int i) { return Part(); }
		virtual bool SetCurrentEmbodiment(int i) { return false; }
		virtual std::vector<Embodiment> GetEmbodiments() { return {}; }
		virtual bool AddEmbodiment(int parent, bool dependent, const std::string& number) { return false; }
		virtual bool DeleteEmbodiment(int i) { return false; }
		virtual bool AddMateConstraint(MateType type, const Node& object1, const Node& object2,
		                               MateDir direction, MateFixed fixed, double value) { return false; }
		virtual Part AddPart(const Part& part, const std::optional<std::string>& filePath) { return Part(); }
		virtual Part AddComponent(const std::string& filePath, int embodiment) { return Part(); }
		// Имя не CreateProcess: так называется макрос Win32
		virtual std::unique_ptr<KProcess3D::Process3DImpl> CreateProcessImpl() { return nullptr; }
		virtual ~Doc3DImpl() = default;
	};

	std::unique_ptr<Doc3DImpl> doc;
	KompasEvent<void()> WhenBeginCloseDocument;
	KompasEvent<void()> WhenCloseDocument;
	KompasEvent<void()> WhenBeginSaveDocument;
	KompasEvent<void()> WhenSaveDocument;
	KompasEvent<void()> WhenActiveDocument;
	
	Doc3D() : doc(nullptr) {} // No document
	Doc3D(std::nullptr_t) : doc(nullptr) {} // No document
	Doc3D(std::unique_ptr<Doc3DImpl> p) : doc(std::move(p)) {}
	std::string GetPath() { return doc->GetPath(); }
	bool IsPart() { return doc->IsPart(); }
	// Есть несохранённые изменения
	bool IsModified() { return doc->IsModified(); }
	// Проекции модели: тип (значение View) и имя ("#Спереди") — для видов чертежа
	std::vector<std::pair<int, std::string>> GetProjections() { return doc->GetProjections(); }
	// Матрица 4×4 проекции модели по имени (ksPlacement::GetMatrix3D)
	std::optional<std::array<double, 16>> GetProjectionMatrix(const std::string& name) { return doc->GetProjectionMatrix(name); }
	// Пользовательская проекция (заменяет одноимённую); матрица — как у GetProjectionMatrix
	bool SetProjection(const std::string& name, const std::array<double, 16>& matrix) { return doc->SetProjection(name, matrix); }
	// Сохранить в родном формате (.m3d/.a3d) по текущему пути
	bool Save() { return doc->Save(); }
	// Сохранить в родном формате под новым именем
	bool SaveAs(const std::string& path) { return doc->SaveAsNative(path); }
	// Копия в формате предыдущей версии КОМПАСа; документ остаётся связан со своим файлом.
	// true — файл записан
	bool SaveAsVersion(const std::string& path, SaveVersion version) { return doc->SaveAsVersion(path, version); }
	bool Rebuild() { return doc->Rebuild(); }
	// Растровый снимок окна модели в PNG
	bool SaveImage(const ImageParams& params, const std::string& path) { return doc->SaveImage(params, path); }
	// Компоненты сборки верхнего уровня (у детали — пусто)
	std::vector<Part> GetComponents() { return doc->GetComponents(); }
	bool DeleteComponent(const Part& component) { return doc->DeleteComponent(component); }
	std::vector<AssemblyMate> GetMates() { return doc->GetMates(); }
	bool DeleteMate(long index) { return doc->DeleteMate(index); }
	Part GetTopPart() { return doc->GetTopPart(); }
	NodeMacro GetEditMacroObject() { return NodeMacro(doc->GetEditMacroObject()); }
	bool SaveAs(const ExportParams& params, const std::string& path) { return doc->SaveAs(params, path); }
	Doc3D& Reopen() { doc->Reopen(); return *this; }
	void Close() { doc->Close(); }
	int GetEmbodimentsCount() { return doc->GetEmbodimentsCount(); }
	std::string GetEmbodimentName(int i) { return doc->GetEmbodimentName(i); }
	Part GetEmbodiment(int i) { return doc->GetEmbodiment(i); }
	bool SetCurrentEmbodiment(int i) { return doc->SetCurrentEmbodiment(i); }
	// Все исполнения; у модели без исполнений — одно базовое
	std::vector<Embodiment> GetEmbodiments() { return doc->GetEmbodiments(); }
	// Новое исполнение — потомок исполнения parent (индекс), номер «01» → обозначение «-01».
	// dependent — зависимое: следует за изменениями родителя. Новое становится текущим
	bool AddEmbodiment(int parent, bool dependent, const std::string& number) { return doc->AddEmbodiment(parent, dependent, number); }
	// КОМПАС не удаляет текущее исполнение и исполнение с потомками
	bool DeleteEmbodiment(int i) { return doc->DeleteEmbodiment(i); }
	operator bool() const { return (bool)doc; }
	bool AddMateConstraint(MateType type, const Node& object1, const Node& object2,
	                       MateDir direction, MateFixed fixed = MateFixedNone, double value = 0.0) {
		return doc->AddMateConstraint(type, object1, object2, direction, fixed, value);
	}
	Part AddPart(const Part& part, const std::optional<std::string>& filePath = std::nullopt) {
		return doc->AddPart(part, filePath);
	}
	// Компонент из файла с выбранным исполнением (индекс исполнения в файле; -1 — текущее).
	// Штатная вставка API7: компонент и его сопряжения сразу видны в дереве
	Part AddComponent(const std::string& filePath, int embodiment = -1) {
		return doc->AddComponent(filePath, embodiment);
	}
	template <typename T>
	T& CreatePorcess() {
		static_assert(std::is_base_of<KProcess3D, T>::value, "T must be derived from KProcess3D");
		std::unique_ptr<T> proc = std::make_unique<T>();
		T& res = *proc;
		proc3D = std::move(proc);
		res.Init(doc->CreateProcessImpl());
		return res;
	}
	friend class KProcess3D;
};

#endif
