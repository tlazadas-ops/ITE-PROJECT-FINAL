// Phase8ReportCard.cpp
// DFCAMCLP - Phase 8: Digital Report Card and PDF Generation
// Provides Admin report card management and Student own report card view.
// PDF generation is implemented manually (PDF 1.4) with no external library dependency.

#include "Phase1App.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <gdiplus.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <vector>
#include <string>
#include <filesystem>

using namespace Gdiplus;

namespace dfcamclp
{
	namespace
	{
		void AssignPage(HWND control, HWND page)
		{
			SetPropW(control, L"DFCAMCLP_PAGE", page);
		}

		HWND RC_Label(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND RC_Button(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"BUTTON", text,
				WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND RC_Edit(HWND parent, HWND page, int id, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
				WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_BORDER,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND RC_Combo(HWND parent, HWND page, int id, int x, int y, int w, HFONT font,
			const std::vector<std::wstring>& items)
		{
			HWND c = CreateWindowExW(0, WC_COMBOBOXW, L"",
				WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
				x, y, w, 240, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			for (const auto& item : items)
				SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
			SendMessageW(c, CB_SETCURSEL, 0, 0);
			return c;
		}

		HWND RC_ListView(HWND parent, HWND page, int id, int x, int y, int w, int h,
			const wchar_t* const* cols, const int* widths, int colCount)
		{
			HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
				WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(lv, page);
			ListView_SetExtendedListViewStyle(lv,
				LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
			for (int i = 0; i < colCount; ++i)
			{
				LVCOLUMNW col{};
				col.mask = LVCF_TEXT | LVCF_WIDTH;
				col.cx = widths[i];
				col.pszText = const_cast<LPWSTR>(cols[i]);
				ListView_InsertColumn(lv, i, &col);
			}
			return lv;
		}

		std::wstring RC_ComboText(HWND parent, int id)
		{
			HWND c = GetDlgItem(parent, id);
			if (!c) return {};
			int idx = static_cast<int>(SendMessageW(c, CB_GETCURSEL, 0, 0));
			if (idx < 0) return {};
			int len = static_cast<int>(SendMessageW(c, CB_GETLBTEXTLEN, idx, 0));
			if (len <= 0) return {};
			std::wstring v(static_cast<size_t>(len) + 1, L'\0');
			SendMessageW(c, CB_GETLBTEXT, idx, reinterpret_cast<LPARAM>(v.data()));
			v.resize(len);
			if (v.rfind(L"All", 0) == 0 || v.rfind(L"Select", 0) == 0)
				return {};
			return v;
		}

		std::wstring RC_ControlText(HWND parent, int id)
		{
			HWND c = GetDlgItem(parent, id);
			if (!c) return {};
			int length = GetWindowTextLengthW(c);
			std::wstring value(static_cast<size_t>(length) + 1, L'\0');
			GetWindowTextW(c, value.data(), length + 1);
			value.resize(length);
			while (!value.empty() && value.front() == L' ') value.erase(value.begin());
			while (!value.empty() && value.back() == L' ') value.pop_back();
			return value;
		}

		std::wstring RC_FormatGwa(double g)
		{
			if (g <= 0.0) return L"N/A";
			wchar_t buf[32]{};
			swprintf_s(buf, L"%.2f", g);
			return buf;
		}

		std::wstring RC_AcademicStanding(double gwa)
		{
			if (gwa <= 0.0) return L"No Grades";
			if (gwa <= 1.49) return L"Excellent";
			if (gwa <= 1.99) return L"Very Good";
			if (gwa <= 2.49) return L"Good";
			if (gwa <= 2.99) return L"Satisfactory";
			if (gwa <= 3.00) return L"Passed";
			return L"Failed";
		}

		// --------------------------------------------------------------------
		// Minimal PDF 1.4 generator (no external library dependency)
		// --------------------------------------------------------------------
		class PdfWriter
		{
		public:
			PdfWriter() = default;

			void beginDocument()
			{
				pageCount_ = 0;
				pageContents_.clear();
				currentContent_.clear();
			}

			void beginPage(double width, double height)
			{
				++pageCount_;
				currentContent_.clear();
				(void)width;
				(void)height;
			}

			void drawText(double x, double y, const std::wstring& text, double fontSize)
			{
				std::string latin1 = WideToLatin1(text);
				std::ostringstream oss;
				oss << "BT\n/F1 " << fontSize << " Tf\n" << x << " " << y << " Td\n("
					<< EscapePdfString(latin1) << ") Tj\nET\n";
				currentContent_ += oss.str();
			}

			void drawLine(double x1, double y1, double x2, double y2)
			{
				std::ostringstream oss;
				oss << x1 << " " << y1 << " " << x2 << " " << y2 << " re S\n";
				currentContent_ += oss.str();
			}

			void drawRect(double x, double y, double w, double h, bool fill = false)
			{
				std::ostringstream oss;
				if (fill)
					oss << x << " " << y << " " << w << " " << h << " re f\n";
				else
					oss << x << " " << y << " " << w << " " << h << " re S\n";
				currentContent_ += oss.str();
			}

			void endPage()
			{
				pageContents_.push_back(currentContent_);
				currentContent_.clear();
			}

			bool saveToFile(const std::wstring& path)
			{
				return writePdf(path);
			}

			bool writePdf(const std::wstring& path)
			{
				if (pageCount_ == 0 || pageContents_.size() != static_cast<size_t>(pageCount_))
					return false;

				std::string pdf;
				pdf += "%PDF-1.4\n";

				// Pages + content streams (objects 4,5, 6,7, ...)
				std::vector<long> offsets;
				offsets.push_back(0); // placeholder for object 0

				// Object 1: catalog
				offsets.push_back(static_cast<long>(pdf.size()));
				pdf += "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";

				// Object 2: pages
				offsets.push_back(static_cast<long>(pdf.size()));
				pdf += "2 0 obj\n<< /Type /Pages /Kids ";
				for (int i = 0; i < pageCount_; ++i)
					pdf += std::to_string(4 + i * 2) + " 0 R ";
				pdf += "/Count " + std::to_string(pageCount_) + " >>\nendobj\n";

				// Object 3: font
				offsets.push_back(static_cast<long>(pdf.size()));
				pdf += "3 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>\nendobj\n";

				// Each page + content
				for (int p = 0; p < pageCount_; ++p)
				{
					int pageObjNum = 4 + p * 2;
					int contentObjNum = pageObjNum + 1;

					offsets.push_back(static_cast<long>(pdf.size()));
					pdf += std::to_string(pageObjNum) + " 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents "
						+ std::to_string(contentObjNum) + " 0 R /Resources << /Font << /F1 3 0 R >> >>\nendobj\n";

					const std::string& content = pageContents_[p];
					offsets.push_back(static_cast<long>(pdf.size()));
					pdf += std::to_string(contentObjNum) + " 0 obj\n<< /Length " + std::to_string(content.size()) + " >>\nstream\n";
					pdf += content;
					if (!content.empty() && content.back() != '\n')
						pdf += "\n";
					pdf += "endstream\nendobj\n";
				}

				// xref
				long xrefOffset = static_cast<long>(pdf.size());
				pdf += "xref\n0 " + std::to_string(offsets.size()) + "\n";
				pdf += "0000000000 65535 f \n";
				for (size_t i = 1; i < offsets.size(); ++i)
				{
					char buf[16];
					sprintf_s(buf, "%010d 00000 n \n", offsets[i]);
					pdf += buf;
				}

				// Trailer
				pdf += "trailer\n<< /Size " + std::to_string(offsets.size()) + " /Root 1 0 R >>\n";
				pdf += "startxref\n" + std::to_string(xrefOffset) + "\n%%EOF\n";

				// Write to file
				std::ofstream file;
				file.open(std::filesystem::path(path), std::ios::binary);
				if (!file.is_open()) return false;
				file.write(pdf.data(), static_cast<std::streamsize>(pdf.size()));
				file.close();
				return true;
			}

		private:
			std::vector<std::string> pageContents_;
			std::string currentContent_;
			int pageCount_ = 0;

			std::string WideToLatin1(const std::wstring& w)
			{
				std::string result;
				result.reserve(w.size());
				for (wchar_t wc : w)
				{
					if (wc <= 0xFF)
						result += static_cast<char>(wc);
					else
						result += '?';
				}
				return result;
			}

			std::string EscapePdfString(const std::string& s)
			{
				std::string result;
				result.reserve(s.size() + 2);
				for (char c : s)
				{
					switch (c)
					{
					case '(': result += "\\("; break;
					case ')': result += "\\)"; break;
					case '\\': result += "\\\\"; break;
					case '\n': result += "\\n"; break;
					case '\r': result += "\\r"; break;
					case '\t': result += "\\t"; break;
					default: result += c; break;
					}
				}
				return result;
			}
		};

		std::wstring FormatUnits(double u)
		{
			wchar_t buf[32]{};
			swprintf_s(buf, (u == static_cast<int>(u)) ? L"%.1f" : L"%.2f", u);
			return std::wstring(buf);
		}
	} // anonymous namespace

	// =========================================================================
	// Admin Report Card Page
	// =========================================================================
	void Application::BuildAdminReportCardPage(HWND parent)
	{
		RC_Label(window_, parent, 8001, L"Report Cards", 260, 30, 350, 38, titleFont_);
		RC_Label(window_, parent, 8002, L"Generate and manage digital report cards for students using saved grade records.", 260, 72, 700, 24, regularFont_);

		// Toolbar: Search
		RC_Label(window_, parent, 8003, L"Search:", 260, 116, 50, 20, regularFont_);
		rcSearchEdit_ = RC_Edit(window_, parent, IDC_RC_SEARCH, 315, 112, 190, 30, regularFont_);
		RC_Button(window_, parent, IDC_RC_SEARCH_BTN, L"Search", 510, 112, 70, 32, regularFont_);
		RC_Button(window_, parent, IDC_RC_CLEAR_SEARCH, L"Clear", 585, 112, 60, 32, regularFont_);

		// Filters row
		RC_Label(window_, parent, 8004, L"Course:", 660, 116, 50, 20, regularFont_);
		rcCourseFilter_ = RC_Combo(window_, parent, IDC_RC_COURSE_FILTER, 710, 112, 120, regularFont_,
			{ L"All Courses", L"BSIS", L"BSIT", L"BSCS", L"BA", L"HRM",
			  L"ENGINEERING", L"EDUC", L"CRIMINOLOGY", L"NURSING", L"FA" });

		RC_Label(window_, parent, 8005, L"Year:", 840, 116, 38, 20, regularFont_);
		rcYearFilter_ = RC_Combo(window_, parent, IDC_RC_YEAR_FILTER, 880, 112, 95, regularFont_,
			{ L"All Years", L"1st Year", L"2nd Year", L"3rd Year", L"4th Year" });

		RC_Label(window_, parent, 8006, L"Semester:", 985, 116, 60, 20, regularFont_);
		rcSemFilter_ = RC_Combo(window_, parent, IDC_RC_SEM_FILTER, 1048, 112, 125, regularFont_,
			{ L"All Semesters", L"1st Semester", L"2nd Semester", L"Summer" });

		RC_Label(window_, parent, 8007, L"Academic Year:", 660, 152, 85, 20, regularFont_);
		rcAcadYearFilter_ = RC_Combo(window_, parent, IDC_RC_ACADYEAR_FILTER, 750, 148, 130, regularFont_,
			{ L"All Years", L"2026-2027", L"2025-2026", L"2024-2025", L"2023-2024" });

		RC_Button(window_, parent, IDC_RC_CLEAR_FILTERS, L"Clear Filters", 895, 148, 105, 32, regularFont_);

		// Summary cards
		RC_Label(window_, parent, 8008, L"Total Students", 272, 200, 110, 16, regularFont_);
		rcStatTotal_ = RC_Label(window_, parent, IDC_RC_STAT_TOTAL, L"0", 272, 218, 110, 32, headerFont_);

		RC_Label(window_, parent, 8009, L"Report Cards Generated", 402, 200, 150, 16, regularFont_);
		rcStatGenerated_ = RC_Label(window_, parent, IDC_RC_STAT_GENERATED, L"0", 402, 218, 110, 32, headerFont_);

		// Student report card table
		const wchar_t* cols[] = {
			L"Student ID", L"Student Name", L"Course / Program",
			L"Year Level", L"Section", L"GWA", L"Academic Status"
		};
		const int widths[] = { 100, 180, 120, 75, 65, 65, 115 };

		rcTable_ = RC_ListView(window_, parent, IDC_RC_TABLE,
			260, 260, 745, 330, cols, widths, 7);

		rcEmptyLabel_ = RC_Label(window_, parent, IDC_RC_EMPTY_LABEL,
			L"No students with grades found for the selected filters.",
			300, 400, 700, 30, mediumFont_);
		ShowWindow(rcEmptyLabel_, SW_HIDE);

		// Action buttons
		RC_Button(window_, parent, IDC_RC_PREVIEW_BTN, L"Preview Report Card", 1020, 260, 160, 36, mediumFont_);
		RC_Button(window_, parent, IDC_RC_GENERATE_PDF_BTN, L"Generate PDF", 1020, 305, 160, 36, mediumFont_);
		RC_Button(window_, parent, IDC_RC_OPEN_PDF_BTN, L"Open PDF", 1020, 350, 160, 36, regularFont_);

		// Preview panel (hidden until a student is selected)
		rcPreviewPanel_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"", WS_CHILD | WS_VSCROLL | WS_CLIPCHILDREN, 260, 250, 920, 420, window_, nullptr, instance_, nullptr);
		AssignPage(rcPreviewPanel_, parent);
		ShowWindow(rcPreviewPanel_, SW_HIDE);
		rcPreviewClose_ = RC_Button(window_, parent, 8099, L"Close Preview", 1045, 210, 130, 32, regularFont_);
		ShowWindow(rcPreviewClose_, SW_HIDE);
	}

	// =========================================================================
	// Student Report Card Page
	// =========================================================================
	void Application::BuildStudentReportCardPage(HWND parent)
	{
		RC_Label(window_, parent, 8101, L"My Report Card", 260, 30, 350, 38, titleFont_);
		RC_Label(window_, parent, 8102, L"View and generate your own digital report card from saved grade records.", 260, 72, 700, 24, regularFont_);

		// Filters
		RC_Label(window_, parent, 8103, L"Semester:", 260, 116, 60, 20, regularFont_);
		srcSemFilter_ = RC_Combo(window_, parent, IDC_SRC_SEM_FILTER, 325, 112, 140, regularFont_,
			{ L"All Semesters", L"1st Semester", L"2nd Semester", L"Summer" });

		RC_Label(window_, parent, 8104, L"Academic Year:", 480, 116, 80, 20, regularFont_);
		srcAcadYearFilter_ = RC_Combo(window_, parent, IDC_SRC_ACADYEAR_FILTER, 565, 112, 130, regularFont_,
			{ L"All Years", L"2026-2027", L"2025-2026", L"2024-2025", L"2023-2024" });

		RC_Button(window_, parent, IDC_SRC_CLEAR_FILTERS, L"Clear Filters", 705, 112, 105, 32, regularFont_);

		// Summary cards
		RC_Label(window_, parent, 8105, L"Your GWA", 272, 160, 100, 16, regularFont_);
		srcStatGwa_ = RC_Label(window_, parent, IDC_SRC_STAT_GWA, L"0.00", 272, 178, 100, 32, headerFont_);

		RC_Label(window_, parent, 8106, L"Your Rank", 400, 160, 100, 16, regularFont_);
		srcStatRank_ = RC_Label(window_, parent, IDC_SRC_STAT_RANK, L"--", 400, 178, 100, 32, headerFont_);

		RC_Label(window_, parent, 8107, L"Academic Standing", 530, 160, 120, 16, regularFont_);
		srcStatStatus_ = RC_Label(window_, parent, IDC_SRC_STAT_STATUS, L"--", 530, 178, 120, 32, headerFont_);

		// Grades table
		const wchar_t* cols[] = {
			L"Subject Code", L"Subject Description", L"Units", L"Final Grade",
			L"Semester", L"Academic Year", L"Remarks"
		};
		const int widths[] = { 120, 300, 75, 100, 120, 120, 90 };

		srcTable_ = RC_ListView(window_, parent, IDC_SRC_TABLE,
			260, 230, 920, 400, cols, widths, 7);

		srcEmpty_ = RC_Label(window_, parent, IDC_SRC_EMPTY_LABEL,
			L"No academic grades recorded for your student profile yet.",
			300, 400, 820, 30, mediumFont_);
		ShowWindow(srcEmpty_, SW_HIDE);

		// Action buttons
		RC_Button(window_, parent, IDC_SRC_GENERATE_PDF_BTN, L"Generate PDF", 260, 650, 150, 36, mediumFont_);
		RC_Button(window_, parent, IDC_SRC_OPEN_PDF_BTN, L"Open PDF", 420, 650, 120, 36, regularFont_);

		RC_Label(window_, parent, 8108, L"Note: Report cards are generated from your finalized grades. You can only view your own report card.", 260, 700, 700, 22, regularFont_);
	}

	// =========================================================================
	// Report Card Data Builder
	// =========================================================================
	ReportCardData Application::BuildReportCardData(const std::wstring& studentId,
		const std::wstring& semester, const std::wstring& academicYear)
	{
		ReportCardData data{};
		data.studentId = studentId;

		const StudentRecord* st = db_.FindById(studentId);
		if (!st) st = store_.FindStudent(studentId);
		if (st)
		{
			data.studentName = st->fullName;
			data.program = st->program;
			data.yearLevel = st->yearLevel;
			data.section = st->section;
			data.academicStatus = st->academicStatus;
		}
		else
		{
			data.studentName = L"Unknown";
		}

		data.semester = semester;
		data.academicYear = academicYear;

		auto grades = db_.GetGrades(studentId, semester, academicYear);
		double totalUnits = 0.0;
		data.gwa = db_.ComputeGWA(grades, totalUnits);
		data.totalUnits = totalUnits;
		data.hasGrades = (totalUnits > 0.0001);
		data.grades = grades;

		// Compute rank among all students in same context
		auto allRanked = ComputeAdminRankings(L"", L"", L"", semester, academicYear);
		for (const auto& entry : allRanked)
		{
			if (entry.studentId == studentId)
			{
				data.rank = entry.rank;
				break;
			}
		}

		return data;
	}

	// =========================================================================
	// Navigation
	// =========================================================================
	void Application::ShowAdminReportCardPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_,
				L"Access denied. Administrator privileges are required for Report Cards.",
				L"Access Control", MB_ICONWARNING);
			return;
		}
		ShowPage(pageReportCard_);
		RefreshAdminReportCardTable();
	}

	void Application::ShowStudentReportCardPage()
	{
		if (!hasCurrentAccount_)
		{
			ShowLoginPage();
			return;
		}
		ShowPage(pageStudentReportCard_);
		RefreshStudentReportCardTable();
	}

	// =========================================================================
	// Admin Report Card Table Refresh
	// =========================================================================
	void Application::RefreshAdminReportCardTable()
	{
		if (!rcTable_) return;

		ListView_DeleteAllItems(rcTable_);

		std::wstring search = RC_ControlText(window_, IDC_RC_SEARCH);
		std::wstring course = RC_ComboText(window_, IDC_RC_COURSE_FILTER);
		std::wstring yearLevel = RC_ComboText(window_, IDC_RC_YEAR_FILTER);
		std::wstring semester = RC_ComboText(window_, IDC_RC_SEM_FILTER);
		std::wstring acadYear = RC_ComboText(window_, IDC_RC_ACADYEAR_FILTER);

		auto ranked = ComputeAdminRankings(search, course, yearLevel, semester, acadYear);

		// Sort by GWA ascending (best first)
		std::sort(ranked.begin(), ranked.end(),
			[](const RankingEntry& a, const RankingEntry& b) {
				if (a.gwa != b.gwa) return a.gwa < b.gwa;
				return a.studentId < b.studentId;
			});

		for (size_t row = 0; row < ranked.size(); ++row)
		{
			const auto& entry = ranked[row];
			LVITEMW item{};
			item.mask = LVIF_TEXT | LVIF_PARAM;
			item.iItem = static_cast<int>(row);
			item.pszText = const_cast<LPWSTR>(entry.studentId.c_str());
			item.lParam = 0;
			ListView_InsertItem(rcTable_, &item);

			ListView_SetItemText(rcTable_, static_cast<int>(row), 1, const_cast<LPWSTR>(entry.studentName.c_str()));
			ListView_SetItemText(rcTable_, static_cast<int>(row), 2, const_cast<LPWSTR>(entry.program.c_str()));
			ListView_SetItemText(rcTable_, static_cast<int>(row), 3, const_cast<LPWSTR>(entry.yearLevel.c_str()));
			ListView_SetItemText(rcTable_, static_cast<int>(row), 4, const_cast<LPWSTR>(entry.section.c_str()));
			ListView_SetItemText(rcTable_, static_cast<int>(row), 5, const_cast<LPWSTR>(RC_FormatGwa(entry.gwa).c_str()));
			ListView_SetItemText(rcTable_, static_cast<int>(row), 6, const_cast<LPWSTR>(entry.academicStatus.c_str()));
		}

		if (!ranked.empty())
		{
			wchar_t buf[32]{};
			swprintf_s(buf, L"%d", static_cast<int>(ranked.size()));
			SetWindowTextW(rcStatTotal_, buf);
			swprintf_s(buf, L"%d", 0);
			SetWindowTextW(rcStatGenerated_, buf);
		}
		else
		{
			SetWindowTextW(rcStatTotal_, L"0");
			SetWindowTextW(rcStatGenerated_, L"0");
		}

		if (rcEmptyLabel_)
		{
			if (ranked.empty())
			{
				SetWindowTextW(rcEmptyLabel_, L"No students with grades found for the selected filters.");
				ShowWindow(rcEmptyLabel_, SW_SHOW);
			}
			else
			{
				ShowWindow(rcEmptyLabel_, SW_HIDE);
			}
		}
	}

	// =========================================================================
	// Student Report Card Table Refresh
	// =========================================================================
	void Application::RefreshStudentReportCardTable()
	{
		if (!srcTable_) return;
		ListView_DeleteAllItems(srcTable_);

		std::wstring studentId = currentAccount_.linkedStudentId;
		if (studentId.empty())
		{
			if (srcEmpty_)
			{
				SetWindowTextW(srcEmpty_, L"Your account is not linked to a verified student record.");
				ShowWindow(srcEmpty_, SW_SHOW);
			}
			SetWindowTextW(srcStatGwa_, L"0.00");
			SetWindowTextW(srcStatRank_, L"--");
			SetWindowTextW(srcStatStatus_, L"--");
			return;
		}

		std::wstring semester = RC_ComboText(window_, IDC_SRC_SEM_FILTER);
		std::wstring acadYear = RC_ComboText(window_, IDC_SRC_ACADYEAR_FILTER);

		auto data = BuildReportCardData(studentId, semester, acadYear);

		SetWindowTextW(srcStatGwa_, RC_FormatGwa(data.gwa).c_str());
		wchar_t rankBuf[32]{};
		if (data.rank > 0)
			swprintf_s(rankBuf, L"%d", data.rank);
		else
			swprintf_s(rankBuf, L"--");
		SetWindowTextW(srcStatRank_, rankBuf);
		SetWindowTextW(srcStatStatus_, RC_AcademicStanding(data.gwa).c_str());

		for (size_t row = 0; row < data.grades.size(); ++row)
		{
			const auto& g = data.grades[row];
			LVITEMW item{};
			item.mask = LVIF_TEXT;
			item.iItem = static_cast<int>(row);
			item.pszText = const_cast<LPWSTR>(g.subjectCode.c_str());
			ListView_InsertItem(srcTable_, &item);

			ListView_SetItemText(srcTable_, static_cast<int>(row), 1, const_cast<LPWSTR>(g.subjectName.c_str()));

			wchar_t ub[32]{};
			swprintf_s(ub, (g.units == static_cast<int>(g.units)) ? L"%.1f" : L"%.2f", g.units);
			ListView_SetItemText(srcTable_, static_cast<int>(row), 2, const_cast<LPWSTR>(ub));

			ListView_SetItemText(srcTable_, static_cast<int>(row), 3, const_cast<LPWSTR>(RC_FormatGwa(g.grade).c_str()));
			ListView_SetItemText(srcTable_, static_cast<int>(row), 4, const_cast<LPWSTR>(g.semester.c_str()));
			ListView_SetItemText(srcTable_, static_cast<int>(row), 5, const_cast<LPWSTR>(g.academicYear.c_str()));

			std::wstring remarks;
			if (g.grade <= 0.0) remarks = L"-";
			else if (g.grade <= 3.00) remarks = L"Passed";
			else remarks = L"Failed";
			ListView_SetItemText(srcTable_, static_cast<int>(row), 6, const_cast<LPWSTR>(remarks.c_str()));
		}

		if (srcEmpty_)
		{
			if (data.grades.empty())
			{
				SetWindowTextW(srcEmpty_, L"No academic grades recorded for your student profile yet.");
				ShowWindow(srcEmpty_, SW_SHOW);
			}
			else
			{
				ShowWindow(srcEmpty_, SW_HIDE);
			}
		}
	}

	// =========================================================================
	// Report Card Preview
	// =========================================================================
	void Application::ShowReportCardPreview(const ReportCardData& data)
	{
		if (!rcPreviewPanel_) return;

		// Clear existing controls in preview panel
		EnumChildWindows(rcPreviewPanel_, [](HWND child, LPARAM) -> BOOL
		{
			DestroyWindow(child);
			return TRUE;
		}, 0);

		int y = 10;
		int x = 10;

		// School header
		HWND school = CreateWindowExW(0, L"STATIC", L"DFCAMCLP", WS_CHILD | WS_VISIBLE,
			x, y, 200, 24, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(school, WM_SETFONT, reinterpret_cast<WPARAM>(titleFont_), TRUE);

		HWND sysName = CreateWindowExW(0, L"STATIC", L"Student Record Management System", WS_CHILD | WS_VISIBLE,
			x, y + 24, 300, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(sysName, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);

		HWND docTitle = CreateWindowExW(0, L"STATIC", L"OFFICIAL REPORT CARD", WS_CHILD | WS_VISIBLE,
			x, y + 50, 250, 22, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(docTitle, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);

		y += 90;

		// Student info section
		HWND lblStudent = CreateWindowExW(0, L"STATIC", L"Student Information", WS_CHILD | WS_VISIBLE,
			x, y, 200, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(lblStudent, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);
		y += 22;

		auto addInfoRow = [&](int rowY, const wchar_t* label, const wchar_t* value)
		{
			HWND l = CreateWindowExW(0, L"STATIC", label, WS_CHILD | WS_VISIBLE,
				x, rowY, 140, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
			SendMessageW(l, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
			HWND v = CreateWindowExW(0, L"STATIC", value, WS_CHILD | WS_VISIBLE,
				x + 150, rowY, 300, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
			SendMessageW(v, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		};

		addInfoRow(y, L"Student Name:", data.studentName.c_str()); y += 22;
		addInfoRow(y, L"Student ID:", data.studentId.c_str()); y += 22;
		addInfoRow(y, L"Course / Program:", data.program.c_str()); y += 22;
		addInfoRow(y, L"Year Level:", data.yearLevel.c_str()); y += 22;
		addInfoRow(y, L"Section:", data.section.c_str()); y += 22;
		addInfoRow(y, L"Semester:", data.semester.empty() ? L"All" : data.semester.c_str()); y += 22;
		addInfoRow(y, L"Academic Year:", data.academicYear.empty() ? L"All" : data.academicYear.c_str()); y += 22;
		addInfoRow(y, L"Academic Status:", data.academicStatus.c_str()); y += 22;
		addInfoRow(y, L"General Weighted Average (GWA):", RC_FormatGwa(data.gwa).c_str()); y += 22;
		addInfoRow(y, L"Total Units:", std::to_wstring(static_cast<int>(data.totalUnits)).c_str()); y += 22;
		if (data.rank > 0)
		{
			wchar_t rankBuf[32]{};
			swprintf_s(rankBuf, L"%d", data.rank);
			addInfoRow(y, L"Class Rank:", rankBuf); y += 22;
		}
		addInfoRow(y, L"Academic Standing:", RC_AcademicStanding(data.gwa).c_str()); y += 26;

		// Grades table header
		HWND lblGrades = CreateWindowExW(0, L"STATIC", L"Subject Grades", WS_CHILD | WS_VISIBLE,
			x, y, 150, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(lblGrades, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);
		y += 22;

		const wchar_t* gcols[] = { L"Subject Code", L"Subject Description", L"Units", L"Final Grade", L"Remarks" };
		const int gwidths[] = { 110, 280, 60, 90, 80 };

		rcGradesTable_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
			WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL,
			x, y, 700, 180, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(rcGradesTable_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		ListView_SetExtendedListViewStyle(rcGradesTable_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

		for (int i = 0; i < 5; ++i)
		{
			LVCOLUMNW col{};
			col.mask = LVCF_TEXT | LVCF_WIDTH;
			col.cx = gwidths[i];
			col.pszText = const_cast<LPWSTR>(gcols[i]);
			ListView_InsertColumn(rcGradesTable_, i, &col);
		}

		for (size_t row = 0; row < data.grades.size(); ++row)
		{
			const auto& g = data.grades[row];
			LVITEMW item{};
			item.mask = LVIF_TEXT;
			item.iItem = static_cast<int>(row);
			item.pszText = const_cast<LPWSTR>(g.subjectCode.c_str());
			ListView_InsertItem(rcGradesTable_, &item);

			ListView_SetItemText(rcGradesTable_, static_cast<int>(row), 1, const_cast<LPWSTR>(g.subjectName.c_str()));

			wchar_t ub[32]{};
			swprintf_s(ub, (g.units == static_cast<int>(g.units)) ? L"%.1f" : L"%.2f", g.units);
			ListView_SetItemText(rcGradesTable_, static_cast<int>(row), 2, const_cast<LPWSTR>(ub));

			ListView_SetItemText(rcGradesTable_, static_cast<int>(row), 3, const_cast<LPWSTR>(RC_FormatGwa(g.grade).c_str()));

			std::wstring remarks;
			if (g.grade <= 0.0) remarks = L"-";
			else if (g.grade <= 3.00) remarks = L"Passed";
			else remarks = L"Failed";
			ListView_SetItemText(rcGradesTable_, static_cast<int>(row), 4, const_cast<LPWSTR>(remarks.c_str()));
		}

		y += 200 + 26;

		// Summary
		HWND lblSummary = CreateWindowExW(0, L"STATIC", L"Summary", WS_CHILD | WS_VISIBLE,
			x, y, 100, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(lblSummary, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);
		y += 22;

		wchar_t summaryBuf[256]{};
		swprintf_s(summaryBuf, L"Total Units: %.1f   |   GWA: %.2f   |   Standing: %s",
			data.totalUnits, data.gwa, RC_AcademicStanding(data.gwa).c_str());
		HWND summary = CreateWindowExW(0, L"STATIC", summaryBuf, WS_CHILD | WS_VISIBLE,
			x, y, 600, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(summary, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		y += 30;

		// Signature section
		HWND lblSig = CreateWindowExW(0, L"STATIC", L"Signature Section", WS_CHILD | WS_VISIBLE,
			x, y, 150, 18, rcPreviewPanel_, nullptr, instance_, nullptr);
		SendMessageW(lblSig, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);
		y += 22;

		addInfoRow(y, L"Prepared by:", L"_______________________"); y += 22;
		addInfoRow(y, L"Checked by:", L"_______________________"); y += 22;
		addInfoRow(y, L"Approved by:", L"_______________________"); y += 22;

		SYSTEMTIME st{};
		GetLocalTime(&st);
		wchar_t dateBuf[64]{};
		swprintf_s(dateBuf, L"Date issued: %04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
		addInfoRow(y, L"", dateBuf);

		ShowWindow(rcPreviewPanel_, SW_SHOW);
		ShowWindow(rcPreviewClose_, SW_SHOW);
		for (int id : { IDC_RC_TABLE, IDC_RC_PREVIEW_BTN, IDC_RC_GENERATE_PDF_BTN, IDC_RC_OPEN_PDF_BTN, IDC_RC_EMPTY_LABEL })
			ShowWindow(GetDlgItem(window_, id), SW_HIDE);
		rcPreviewScrollPos_ = 0;
		rcPreviewContentHeight_ = y + 20;
		SCROLLINFO scroll{}; scroll.cbSize = sizeof(scroll); scroll.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
		scroll.nMin = 0; scroll.nMax = (std::max)(0, rcPreviewContentHeight_ - 1); scroll.nPage = 420; scroll.nPos = 0;
		SetScrollInfo(rcPreviewPanel_, SB_VERT, &scroll, TRUE);
	}

	// =========================================================================
	// PDF Generation
	// =========================================================================
	bool Application::GenerateReportCardPDF(const ReportCardData& data, HWND owner)
	{
		if (!data.hasGrades)
		{
			MessageBoxW(owner, L"Cannot generate report card: no finalized grades available.",
				L"Report Card", MB_ICONWARNING);
			return false;
		}

		// Let user choose save location
		IFileSaveDialog* pSaveDlg = nullptr;
		if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_ALL,
			IID_PPV_ARGS(&pSaveDlg))))
		{
			MessageBoxW(owner, L"Failed to create file save dialog.", L"PDF Error", MB_ICONERROR);
			return false;
		}

		// Set default filename
		std::wstring defaultName = L"DFCAMCLP_ReportCard_" + data.studentId + L"_";
		if (!data.semester.empty()) defaultName += data.semester + L"_";
		if (!data.academicYear.empty()) defaultName += data.academicYear;
		defaultName += L".pdf";

		COMDLG_FILTERSPEC filterSpec[] = {
			{ L"PDF Files", L"*.pdf" }
		};
		pSaveDlg->SetFileTypes(1, filterSpec);
		pSaveDlg->SetDefaultExtension(L"pdf");
		pSaveDlg->SetFileName(defaultName.c_str());

		if (FAILED(pSaveDlg->Show(owner)))
		{
			pSaveDlg->Release();
			return false; // user cancelled
		}

		IShellItem* pItem = nullptr;
		if (FAILED(pSaveDlg->GetResult(&pItem)))
		{
			pSaveDlg->Release();
			return false;
		}

		PWSTR filePath = nullptr;
		if (FAILED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &filePath)))
		{
			pItem->Release();
			pSaveDlg->Release();
			return false;
		}

		std::wstring savePath(filePath);
		CoTaskMemFree(filePath);
		pItem->Release();
		pSaveDlg->Release();

		// Track last generated PDF path for "Open PDF"
		lastPdfPath_ = savePath;

		// Build PDF
		PdfWriter pdf;
		pdf.beginDocument();

		// Page 1
		pdf.beginPage(612.0, 792.0);

		// Margins
		double mx = 54.0;   // ~0.75 inch
		double my = 54.0;
		double contentWidth = 612.0 - 2 * mx;

		// School header
		pdf.drawText(mx, 792 - my - 30, L"DFCAMCLP", 20);
		pdf.drawText(mx, 792 - my - 50, L"Student Record Management System", 12);
		pdf.drawText(mx, 792 - my - 74, L"OFFICIAL REPORT CARD", 14);

		// Horizontal line
		pdf.drawLine(mx, 792 - my - 90, mx + contentWidth, 792 - my - 90);

		// Student info
		double y = 792 - my - 115;
		auto addInfoPdf = [&](double& cy, const wchar_t* label, const wchar_t* value)
		{
			pdf.drawText(mx, cy, label, 10);
			pdf.drawText(mx + 150, cy, value, 10);
			cy -= 18;
		};

		addInfoPdf(y, L"Student Name:", data.studentName.c_str());
		addInfoPdf(y, L"Student ID:", data.studentId.c_str());
		addInfoPdf(y, L"Course / Program:", data.program.c_str());
		addInfoPdf(y, L"Year Level:", data.yearLevel.c_str());
		addInfoPdf(y, L"Section:", data.section.c_str());
		addInfoPdf(y, L"Semester:", data.semester.empty() ? L"All" : data.semester.c_str());
		addInfoPdf(y, L"Academic Year:", data.academicYear.empty() ? L"All" : data.academicYear.c_str());
		addInfoPdf(y, L"Academic Status:", data.academicStatus.c_str());
		addInfoPdf(y, L"General Weighted Average (GWA):", RC_FormatGwa(data.gwa).c_str());

		wchar_t unitsBuf[32]{};
		swprintf_s(unitsBuf, L"%.1f", data.totalUnits);
		addInfoPdf(y, L"Total Units:", unitsBuf);

		if (data.rank > 0)
		{
			wchar_t rankBuf[32]{};
			swprintf_s(rankBuf, L"%d", data.rank);
			addInfoPdf(y, L"Class Rank:", rankBuf);
		}

		addInfoPdf(y, L"Academic Standing:", RC_AcademicStanding(data.gwa).c_str());
		y -= 12; // extra space

		// Table column headers helper
		auto drawTableHeaders = [&](double atY)
		{
			pdf.drawText(mx, atY + 16, L"Subject Grades", 12);
			double hx = mx;
			pdf.drawText(hx, atY, L"Subject Code", 9); hx += 100;
			pdf.drawText(hx, atY, L"Subject Description", 9); hx += 210;
			pdf.drawText(hx, atY, L"Units", 9); hx += 50;
			pdf.drawText(hx, atY, L"Final Grade", 9); hx += 70;
			pdf.drawText(hx, atY, L"Remarks", 9);
			pdf.drawLine(mx, atY - 4, mx + contentWidth, atY - 4);
		};

		// Grades table header
		drawTableHeaders(y);
		y -= 18;

		// Table rows
		for (const auto& g : data.grades)
		{
			if (y < 120) // Need room for row and bottom margin
			{
				pdf.endPage();
				pdf.beginPage(612.0, 792.0);
				y = 792 - my - 30;
				drawTableHeaders(y);
				y -= 18;
			}

			double tx = mx;
			pdf.drawText(tx, y, g.subjectCode.c_str(), 9); tx += 100;
			pdf.drawText(tx, y, g.subjectName.c_str(), 9); tx += 210;
			pdf.drawText(tx, y, FormatUnits(g.units).c_str(), 9); tx += 50;
			pdf.drawText(tx, y, RC_FormatGwa(g.grade).c_str(), 9); tx += 70;

			std::wstring remarks;
			if (g.grade <= 0.0) remarks = L"-";
			else if (g.grade <= 3.00) remarks = L"Passed";
			else remarks = L"Failed";
			pdf.drawText(tx, y, remarks.c_str(), 9);

			y -= 16;
		}

		// Check if there is enough vertical room for Summary + Signature (requires ~160 points)
		if (y < 180)
		{
			pdf.endPage();
			pdf.beginPage(612.0, 792.0);
			y = 792 - my - 30;
		}

		// Summary section
		y -= 10;
		pdf.drawText(mx, y, L"Summary", 12);
		pdf.drawLine(mx, y - 4, mx + contentWidth, y - 4);
		y -= 18;

		wchar_t summaryBuf[256]{};
		swprintf_s(summaryBuf, L"Total Units: %.1f   |   GWA: %.2f   |   Standing: %s",
			data.totalUnits, data.gwa, RC_AcademicStanding(data.gwa).c_str());
		pdf.drawText(mx, y, summaryBuf, 10);

		if (data.rank > 0)
		{
			wchar_t rankBuf[32]{};
			swprintf_s(rankBuf, L"Class Rank: %d", data.rank);
			pdf.drawText(mx, y - 16, rankBuf, 10);
			y -= 16;
		}

		y -= 30;

		// Signature section
		pdf.drawText(mx, y, L"Signature Section", 12);
		pdf.drawLine(mx, y - 4, mx + contentWidth, y - 4);
		y -= 18;

		pdf.drawText(mx, y, L"Prepared by: _______________________", 10);
		y -= 18;
		pdf.drawText(mx, y, L"Checked by:  _______________________", 10);
		y -= 18;
		pdf.drawText(mx, y, L"Approved by: _______________________", 10);
		y -= 18;

		SYSTEMTIME st{};
		GetLocalTime(&st);
		wchar_t dateBuf[64]{};
		swprintf_s(dateBuf, L"Date issued: %04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
		pdf.drawText(mx, y, dateBuf, 10);

		pdf.endPage();

		// Save PDF
		bool ok = pdf.writePdf(savePath);
		if (!ok)
		{
			MessageBoxW(owner, L"Failed to save PDF report card.", L"PDF Error", MB_ICONERROR);
			return false;
		}

		MessageBoxW(owner, (savePath + L"\nReport card PDF generated successfully.").c_str(),
			L"PDF Generated", MB_ICONINFORMATION);
		return true;
	}
} // namespace dfcamclp
