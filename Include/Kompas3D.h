#ifndef _KOMPAS3D_H_
#define _KOMPAS3D_H_

#include "Doc3D.h"
#include "Drawing.h"
#include "Specification.h"
#include "Node/Sketch.h"
#include "Node/BaseExtrusion.h"
#include "Node/BossExtrusion.h"
#include "Node/CutExtrusion.h"
#include "Node/CutEvolution.h"
#include "Node/CutRotated.h"
#include "Node/Rotated.h"
#include "Node/Fillet.h"
#include "Node/Features.h"
#include "Node/MeshCopy.h"
#include "Node/CircularCopy.h"
#include "ThreadSpec.h"
#include "Node/ThreadDesignation.h"
#include "Node/CylindricSpiral.h"
#include "Node/Surfaces.h"
#include "Node/SheetMetal.h"

#include "Panel.h"

#include <map>
#include <optional>
#include <string_view>
#include <variant>

class Kompas3D {
public:
	using LibraryParameter = std::variant<int, double, std::string, bool>;
	using LibraryParameters = std::map<std::string, LibraryParameter>;

	class Kompas3DImpl {
	public:
		using LibraryParameter = Kompas3D::LibraryParameter;

		virtual Doc3D GetActiveDocument3D() { return Doc3D(); }
		virtual Doc3D Open3D(std::string path, bool visible) { return Doc3D(); }
		virtual Doc3D New3D(bool assembly, bool visible) { return Doc3D(); }
		virtual Drawing NewDrawing(bool visible) { return Drawing(); }
		virtual Specification NewSpecification(bool visible) { return Specification(); }
		virtual Drawing GetActiveDrawing() { return Drawing(); }
		virtual Drawing OpenDrawing(const std::string& path, bool visible) { return Drawing(); }
		virtual int ActiveDocumentType() { return 0; }
		virtual int SetHideMessage(int mode) { return 0; }
		virtual int CloseAll(bool save) { return 0; }
		virtual std::vector<std::pair<std::string, int>> ListDocuments() { return {}; }
		virtual void Message(const std::string& txt) {}
		virtual void Error(const std::string& txt) {}
		virtual std::string SystemPath(long type) { return std::string(); }
		virtual bool ExecuteLibraryCommand(std::variant<std::string_view, int> library, int commandId,
		                                   const LibraryParameters& parameters) {
			throw Kompas3DException("Запуск команд библиотек требует подключения через API7");
		}
		virtual bool HasLibraryParameters() { return false; }
		virtual bool ReadLibraryParameter(std::string_view name, LibraryParameter& value) { return false; }
		virtual std::unique_ptr<Panel::PanelImpl> CreatePanel() { return nullptr; }
		virtual ~Kompas3DImpl() = default;
	};

	inline static KompasEvent<void()> WhenConnect;
	inline static KompasEvent<bool(Doc3D& doc, int docType)>  WhenCreateDocument;
	inline static KompasEvent<bool(Doc3D& doc, int docType)>  WhenOpenDocument;
	
	Kompas3D() = delete;
	static Doc3D GetActiveDocument3D() { return kompas->GetActiveDocument3D(); }
	static Doc3D Open3D(std::string path, bool visible = true) { return kompas->Open3D(path, visible); }
	// Новый документ: деталь (assembly = false) или сборка
	static Doc3D New3D(bool assembly = false, bool visible = true) { return kompas->New3D(assembly, visible); }
	// Новый чертёж (лист по умолчанию — A4 книжный с основной надписью)
	static Drawing NewDrawing(bool visible = true) { return kompas->NewDrawing(visible); }
	// Новая спецификация (стиль по умолчанию — ГОСТ 2.106, форма 1)
	static Specification NewSpecification(bool visible = true) { return kompas->NewSpecification(visible); }
	// Активный документ, если это чертёж; иначе пустой Drawing
	static Drawing GetActiveDrawing() { return kompas->GetActiveDrawing(); }
	// Открыть .cdw (уже открытый — активировать)
	static Drawing OpenDrawing(const std::string& path, bool visible = true) { return kompas->OpenDrawing(path, visible); }
	// Тип активного документа: значение DocumentTypeEnum (0 — нет, 1 — чертёж, 2 — фрагмент,
	// 3 — спецификация, 4 — деталь, 5 — сборка, 6 — текстовый)
	static int ActiveDocumentType() { return kompas->ActiveDocumentType(); }
	// Модальные вопросы КОМПАСа (ksHideMessageEnum): 0 — показывать, 1 — отвечать «Да» без
	// показа, 2 — «Нет». Возвращает прежний режим
	static int SetHideMessage(int mode) { return kompas->SetHideMessage(mode); }
	// Закрыть все документы (save = false — без сохранения); число закрытых
	static int CloseAll(bool save = false) { return kompas->CloseAll(save); }
	// Открытые документы: путь (или имя, если не сохранён) и тип (DocumentTypeEnum)
	static std::vector<std::pair<std::string, int>> ListDocuments() { return kompas->ListDocuments(); }
	static void Message(const std::string& txt) { kompas->Message(txt); }
	static void Error(const std::string& txt) { kompas->Error(txt); }
	static std::string SystemPath(long type) { return kompas->SystemPath(type); }
	static std::unique_ptr<Panel::PanelImpl> CreatePanel() { return kompas->CreatePanel(); }
	static std::string ConfigPath() { return SystemPath(3 /*ksConfigurations*/); }
	// Синхронный вызов команды прикладной библиотеки по имени или по её UniqueId.
	static bool ExecuteLibraryCommand(std::string_view libraryName, int commandId,
	                                  const LibraryParameters& parameters = {}) {
		return kompas->ExecuteLibraryCommand(libraryName, commandId, parameters);
	}
	static bool ExecuteLibraryCommand(int libraryId, int commandId,
	                                  const LibraryParameters& parameters = {}) {
		return kompas->ExecuteLibraryCommand(libraryId, commandId, parameters);
	}
	// Внешние параметры доступны во время выполнения команды библиотеки.
	static bool HasLibraryParameters() { return kompas->HasLibraryParameters(); }
	// T: int, double, std::string (UTF-8) или bool. Если свойства нет, возвращает nullopt.
	template <typename T>
	static std::optional<T> GetLibraryParameter(std::string_view name) {
		Kompas3DImpl::LibraryParameter value(std::in_place_type<T>);
		if (!kompas->ReadLibraryParameter(name, value)) return std::nullopt;
		return std::get<T>(std::move(value));
	}
	static void RunCommand(uint32_t comm);
	static std::string Cp1251ToUtf8(const char* cp1251Str);
	static std::string Utf8ToCp1251(const std::string& utf8Str);
	static void SetKompas(std::unique_ptr<Kompas3DImpl> app) { kompas = std::move(app); }
	static bool ComConnect(bool open = false, bool visible = true);
	static void ComDisconnect();
	
//	friend class Panel;
//	friend class KProcess3D;

private:
	inline static std::unique_ptr<Kompas3DImpl> kompas = std::make_unique<Kompas3DImpl>();
//	static IUnknown* CreatePropertyManager();
//	static IUnknown* CreateProcessParam();
};

// Определено здесь: панели нужна фабрика реализации из Kompas3D
inline bool Panel::Create() { return Build(Kompas3D::CreatePanel()); }

#endif
