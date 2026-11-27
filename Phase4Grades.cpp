#include "Phase1App.h"

#include <commctrl.h>
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <iomanip>
#include <sstream>

namespace dfcamclp
{
	namespace
	{
		void AssignPage(HWND control, HWND page)
		{
			SetPropW(control, L"DFCAMCLP_PAGE", page);
		}

		HWND PhaseLabel(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int width, int height, HFONT font)
		{
			HWND control = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AssignPage(control, page);
			SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return control;
		}

		HWND PhaseEdit(HWND parent, HWND page, int id, int x, int y, int width, int height, HFONT font, DWORD extra = 0)
		{
			HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | extra, x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AssignPage(control, page);
			SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return control;
		}

		HWND PhaseButton(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int width, int height, HFONT font)
		{
			HWND control = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AssignPage(control, page);
			SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return control;
		}

		HWND PhaseCombo(HWND parent, HWND page, int id, int x, int y, int width, HFONT font, const std::vector<std::wstring>& values)
		{
			HWND control = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, x, y, width, 240, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AssignPage(control, page);
			SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			for (const auto& value : values)
			{
				SendMessageW(control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value.c_str()));
			}
			SendMessageW(control, CB_SETCURSEL, 0, 0);
			return control;
		}

		std::wstring ControlText(HWND parent, int id)
		{
			HWND control = GetDlgItem(parent, id);
			if (!control) return {};
			int length = GetWindowTextLengthW(control);
			std::wstring value(static_cast<size_t>(length) + 1, L'\0');
			GetWindowTextW(control, value.data(), length + 1);
			value.resize(length);
			while (!value.empty() && value.front() == L' ') value.erase(value.begin());
			while (!value.empty() && value.back() == L' ') value.pop_back();
			return value;
		}

		std::wstring SelectedComboText(HWND parent, int id)
		{
			HWND control = GetDlgItem(parent, id);
			if (!control) return {};
			int index = static_cast<int>(SendMessageW(control, CB_GETCURSEL, 0, 0));
			if (index < 0) return {};
			int length = static_cast<int>(SendMessageW(control, CB_GETLBTEXTLEN, index, 0));
			if (length <= 0) return {};
			std::wstring value(static_cast<size_t>(length) + 1, L'\0');
			SendMessageW(control, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(value.data()));
			value.resize(length);
			if (value.rfind(L"All", 0) == 0 || value.rfind(L"Select", 0) == 0)
			{
				return {};
			}
			return value;
		}

		std::wstring FormatGrade(double g)
		{
			if (g <= 0.0) return L"N/A";
			wchar_t buf[32]{};
			swprintf_s(buf, L"%.2f", g);
			return buf;
		}

		std::wstring FormatUnits(double u)
		{
			wchar_t buf[32]{};
			swprintf_s(buf, (u == static_cast<int>(u)) ? L"%.1f" : L"%.2f", u);
			return buf;
		}

		std::wstring GradeRemarks(double g)
		{
			if (g <= 0.0) return L"-";
			if (g <= 3.00) return L"Passed";
			return L"Failed";
		}
	}

	// -------------------------------------------------------------------------
	// Admin Grade Management Page
	// -------------------------------------------------------------------------
	void Application::BuildAdminGradesPage(HWND parent)
	{
		PhaseLabel(window_, parent, 2501, L"Grade Management", 260, 30, 500, 38, titleFont_);
		PhaseLabel(window_, parent, 2502, L"Record, evaluate, and manage student subject grades and academic GWA.", 260, 72, 650, 24, regularFont_);
		PhaseButton(window_, parent, IDC_GRADES_ADD_BTN, L"+ Add Subject Grade", 990, 30, 190, 38, mediumFont_);

		// Toolbar: Student Selector, Semester Filter, Academic Year Filter, Clear Filters
		PhaseLabel(window_, parent, 2503, L"Student:", 260, 116, 60, 20, regularFont_);
		gradesStudentCombo_ = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 325, 112, 280, 260, window_, reinterpret_cast<HMENU>(IDC_GRADES_STUDENT_COMBO), GetModuleHandleW(nullptr), nullptr);
		AssignPage(gradesStudentCombo_, parent);
		SendMessageW(gradesStudentCombo_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);

		gradesSemCombo_ = PhaseCombo(window_, parent, IDC_GRADES_SEM_FILTER, 615, 112, 140, regularFont_,
			{ L"All Semesters", L"1st Semester", L"2nd Semester", L"Summer" });

		gradesYearCombo_ = PhaseCombo(window_, parent, IDC_GRADES_YEAR_FILTER, 765, 112, 130, regularFont_,
			{ L"All Years", L"2026-2027", L"2025-2026", L"2024-2025", L"2023-2024" });

		PhaseButton(window_, parent, IDC_GRADES_CLEAR_FILTERS, L"Clear Filters", 905, 112, 105, 32, regularFont_);

		// Summary Banner / GWA Cards (x=260, y=152, w=920, h=68)
		gradesStudentInfoLabel_ = PhaseLabel(window_, parent, IDC_GRADES_STUDENT_INFO, L"Please select a student to view academic records.", 275, 158, 380, 48, regularFont_);

		PhaseLabel(window_, parent, 2504, L"Semester GWA", 670, 158, 110, 18, regularFont_);
		gradesGwaSemLabel_ = PhaseLabel(window_, parent, IDC_GRADES_GWA_SEM_VAL, L"0.00", 670, 178, 110, 28, headerFont_);

		PhaseLabel(window_, parent, 2505, L"Year GWA", 790, 158, 100, 18, regularFont_);
		gradesGwaYearLabel_ = PhaseLabel(window_, parent, IDC_GRADES_GWA_YEAR_VAL, L"0.00", 790, 178, 100, 28, headerFont_);

		PhaseLabel(window_, parent, 2506, L"Cumulative GWA", 900, 158, 120, 18, regularFont_);
		gradesGwaCumLabel_ = PhaseLabel(window_, parent, IDC_GRADES_GWA_CUM_VAL, L"0.00", 900, 178, 120, 28, headerFont_);

		PhaseLabel(window_, parent, 2507, L"Total Units", 1030, 158, 100, 18, regularFont_);
		gradesTotalUnitsLabel_ = PhaseLabel(window_, parent, IDC_GRADES_TOTAL_UNITS_VAL, L"0.0", 1030, 178, 100, 28, headerFont_);

		// Grades Table (ListView)
		gradesTable_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
			WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
			260, 230, 920, 365, window_, reinterpret_cast<HMENU>(IDC_GRADES_TABLE), GetModuleHandleW(nullptr), nullptr);
		AssignPage(gradesTable_, parent);
		SendMessageW(gradesTable_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		ListView_SetExtendedListViewStyle(gradesTable_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

		const wchar_t* columns[] = { L"Subject Code", L"Subject Description", L"Units", L"Grade", L"Semester", L"Academic Year", L"Remarks" };
		const int widths[] = { 120, 290, 75, 75, 125, 120, 100 };
		for (int i = 0; i < 7; ++i)
		{
			LVCOLUMNW col{};
			col.mask = LVCF_TEXT | LVCF_WIDTH;
			col.cx = widths[i];
			col.pszText = const_cast<LPWSTR>(columns[i]);
			ListView_InsertColumn(gradesTable_, i, &col);
		}

		// Empty state label
		gradesEmptyLabel_ = CreateWindowExW(0, L"STATIC", L"No subject grades recorded for this student. Click '+ Add Subject Grade' to add entries.",
			WS_CHILD | SS_CENTER, 310, 390, 820, 30, window_, reinterpret_cast<HMENU>(IDC_GRADES_EMPTY_LABEL), GetModuleHandleW(nullptr), nullptr);
		AssignPage(gradesEmptyLabel_, parent);
		SendMessageW(gradesEmptyLabel_, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);

		// Action buttons
		PhaseButton(window_, parent, IDC_GRADES_EDIT_BTN, L"Edit Grade", 910, 608, 125, 36, regularFont_);
		PhaseButton(window_, parent, IDC_GRADES_DELETE_BTN, L"Delete Grade", 1045, 608, 135, 36, regularFont_);

		PhaseLabel(window_, parent, 2508, L"Double-click any grade entry to edit details. All changes update GWA automatically.", 260, 614, 630, 22, regularFont_);
	}

	// -------------------------------------------------------------------------
	// Grade Entry / Edit Form Page
	// -------------------------------------------------------------------------
	void Application::BuildGradeFormPage(HWND parent)
	{
		PhaseLabel(window_, parent, IDC_GRADEFORM_TITLE, L"Add Subject Grade", 260, 30, 500, 38, titleFont_);
		PhaseLabel(window_, parent, IDC_GRADEFORM_SUBTITLE, L"Enter subject details, academic units, numerical grade, and semester.", 260, 72, 600, 24, regularFont_);
		PhaseButton(window_, parent, IDC_GRADEFORM_SAVE, L"Save Grade", 910, 30, 140, 38, mediumFont_);
		PhaseButton(window_, parent, IDC_GRADEFORM_CANCEL, L"Cancel", 1060, 30, 120, 38, regularFont_);

		// Card 1: Student and Subject Information (x = 275)
		PhaseLabel(window_, parent, 2601, L"Student & Subject Details", 275, 115, 380, 24, headerFont_);

		PhaseLabel(window_, parent, 2602, L"Student ID *", 275, 148, 200, 18, regularFont_);
		HWND idEdit = PhaseEdit(window_, parent, IDC_GRADEFORM_STUDENT_ID, 275, 168, 400, 30, regularFont_);
		SendMessageW(idEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. 2026-0001"));

		PhaseLabel(window_, parent, 2603, L"Student Name", 275, 208, 200, 18, regularFont_);
		HWND nameEdit = PhaseEdit(window_, parent, IDC_GRADEFORM_STUDENT_NAME, 275, 228, 400, 30, regularFont_, ES_READONLY);

		PhaseLabel(window_, parent, 2604, L"Subject Code *", 275, 268, 200, 18, regularFont_);
		HWND subjCode = PhaseEdit(window_, parent, IDC_GRADEFORM_SUBJ_CODE, 275, 288, 400, 30, regularFont_);
		SendMessageW(subjCode, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. IT311, CS101"));

		PhaseLabel(window_, parent, 2605, L"Subject Name / Title *", 275, 328, 300, 18, regularFont_);
		HWND subjName = PhaseEdit(window_, parent, IDC_GRADEFORM_SUBJ_NAME, 275, 348, 400, 30, regularFont_);
		SendMessageW(subjName, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. Database Management Systems 2"));

		PhaseLabel(window_, parent, 2606, L"Grading Scale Reference:", 275, 395, 400, 18, mediumFont_);
		PhaseLabel(window_, parent, 2607,
			L"1.00 (97-100% Excellent)    1.25 (94-96% Very Good)\n"
			L"1.50 (91-93% Very Good)    1.75 (88-90% Good)\n"
			L"2.00 (85-87% Good)             2.25 (82-84% Satisfactory)\n"
			L"2.50 (79-81% Satisfactory) 2.75 (76-78% Fair)\n"
			L"3.00 (75% Passed)               5.00 (Failed)", 275, 418, 400, 100, regularFont_);

		// Card 2: Academic Term & Evaluation (x = 735)
		PhaseLabel(window_, parent, 2610, L"Academic Term & Evaluation", 735, 115, 380, 24, headerFont_);

		PhaseLabel(window_, parent, 2611, L"Subject Credit Units * (e.g. 1.0 - 6.0)", 735, 148, 350, 18, regularFont_);
		HWND unitsEdit = PhaseEdit(window_, parent, IDC_GRADEFORM_UNITS, 735, 168, 400, 30, regularFont_);
		SendMessageW(unitsEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. 3.0"));

		PhaseLabel(window_, parent, 2612, L"Numerical Grade * (1.00 - 5.00)", 735, 208, 350, 18, regularFont_);
		HWND gradeEdit = PhaseEdit(window_, parent, IDC_GRADEFORM_GRADE, 735, 228, 400, 30, regularFont_);
		SendMessageW(gradeEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. 1.25"));

		PhaseLabel(window_, parent, 2613, L"Semester *", 735, 268, 200, 18, regularFont_);
		PhaseCombo(window_, parent, IDC_GRADEFORM_SEMESTER, 735, 288, 400, regularFont_,
			{ L"Select Semester", L"1st Semester", L"2nd Semester", L"Summer" });

		PhaseLabel(window_, parent, 2614, L"Academic Year *", 735, 328, 200, 18, regularFont_);
		HWND yrEdit = PhaseEdit(window_, parent, IDC_GRADEFORM_YEAR, 735, 348, 400, 30, regularFont_);
		SendMessageW(yrEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. 2025-2026"));

		// Message Banner
		PhaseLabel(window_, parent, IDC_GRADEFORM_MESSAGE, L"", 735, 395, 400, 50, regularFont_);

		// Bottom Buttons
		PhaseButton(window_, parent, IDC_GRADEFORM_SAVE_BOTTOM, L"Save Grade", 735, 465, 195, 38, mediumFont_);
		PhaseButton(window_, parent, IDC_GRADEFORM_CANCEL_BOTTOM, L"Cancel", 940, 465, 195, 38, regularFont_);
	}

	// -------------------------------------------------------------------------
	// Student View Grade Page
	// -------------------------------------------------------------------------
	void Application::BuildStudentGradesPage(HWND parent)
	{
		PhaseLabel(window_, parent, 2701, L"My Academic Grades", 260, 30, 500, 38, titleFont_);
		PhaseLabel(window_, parent, 2702, L"Official subject grades, credit units, and General Weighted Average (GWA).", 260, 72, 700, 24, regularFont_);

		// Filter toolbar
		PhaseLabel(window_, parent, 2703, L"Filter:", 260, 116, 50, 20, regularFont_);
		stuGradesSemCombo_ = PhaseCombo(window_, parent, IDC_STUGRADES_SEM_FILTER, 315, 112, 160, regularFont_,
			{ L"All Semesters", L"1st Semester", L"2nd Semester", L"Summer" });

		stuGradesYearCombo_ = PhaseCombo(window_, parent, IDC_STUGRADES_YEAR_FILTER, 490, 112, 150, regularFont_,
			{ L"All Years", L"2026-2027", L"2025-2026", L"2024-2025", L"2023-2024" });

		PhaseButton(window_, parent, IDC_STUGRADES_CLEAR_FILTERS, L"Clear Filters", 655, 112, 105, 32, regularFont_);

		// Summary Banner / GWA Cards (x=260, y=152, w=920, h=68)
		PhaseLabel(window_, parent, 2704, L"Academic Standing:\nOfficial Student Evaluation", 275, 158, 250, 48, regularFont_);

		PhaseLabel(window_, parent, 2705, L"Semester GWA", 560, 158, 120, 18, regularFont_);
		stuGradesGwaSemLabel_ = PhaseLabel(window_, parent, IDC_STUGRADES_GWA_SEM, L"0.00", 560, 178, 120, 28, headerFont_);

		PhaseLabel(window_, parent, 2706, L"Year GWA", 710, 158, 120, 18, regularFont_);
		stuGradesGwaYearLabel_ = PhaseLabel(window_, parent, IDC_STUGRADES_GWA_YEAR, L"0.00", 710, 178, 120, 28, headerFont_);

		PhaseLabel(window_, parent, 2707, L"Cumulative GWA", 860, 158, 130, 18, regularFont_);
		stuGradesGwaCumLabel_ = PhaseLabel(window_, parent, IDC_STUGRADES_GWA_CUM, L"0.00", 860, 178, 130, 28, headerFont_);

		PhaseLabel(window_, parent, 2708, L"Total Units Earned", 1020, 158, 140, 18, regularFont_);
		stuGradesUnitsLabel_ = PhaseLabel(window_, parent, IDC_STUGRADES_UNITS, L"0.0", 1020, 178, 140, 28, headerFont_);

		// Read-only Grades Table
		studentGradesTable_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
			WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
			260, 230, 920, 420, window_, reinterpret_cast<HMENU>(IDC_STUGRADES_TABLE), GetModuleHandleW(nullptr), nullptr);
		AssignPage(studentGradesTable_, parent);
		SendMessageW(studentGradesTable_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		ListView_SetExtendedListViewStyle(studentGradesTable_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

		const wchar_t* columns[] = { L"Subject Code", L"Subject Description", L"Units", L"Grade", L"Semester", L"Academic Year", L"Remarks" };
		const int widths[] = { 120, 310, 75, 75, 125, 120, 90 };
		for (int i = 0; i < 7; ++i)
		{
			LVCOLUMNW col{};
			col.mask = LVCF_TEXT | LVCF_WIDTH;
			col.cx = widths[i];
			col.pszText = const_cast<LPWSTR>(columns[i]);
			ListView_InsertColumn(studentGradesTable_, i, &col);
		}

		// Empty state label
		studentGradesEmptyLabel_ = CreateWindowExW(0, L"STATIC", L"No academic grades recorded for your student profile yet.",
			WS_CHILD | SS_CENTER, 310, 400, 820, 30, window_, reinterpret_cast<HMENU>(IDC_STUGRADES_EMPTY_LABEL), GetModuleHandleW(nullptr), nullptr);
		AssignPage(studentGradesEmptyLabel_, parent);
		SendMessageW(studentGradesEmptyLabel_, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);

		PhaseLabel(window_, parent, 2709, L"Note: Grades are posted and certified by the DFCAMCLP Registrar and College Faculty.", 260, 660, 700, 22, regularFont_);
	}

	// -------------------------------------------------------------------------
	// Navigation & State Management
	// -------------------------------------------------------------------------
	void Application::ShowAdminGradesPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_, L"Access denied. Administrator privileges are required to manage grades.", L"Access Control", MB_ICONWARNING);
			return;
		}

		ShowPage(pageGrades_);
		PopulateStudentSelector();
		RefreshAdminGradesTable();
	}

	void Application::ShowStudentGradesPage()
	{
		if (!hasCurrentAccount_)
		{
			ShowLoginPage();
			return;
		}

		ShowPage(pageStudentGrades_);
		RefreshStudentGradesTable();
	}

	void Application::PopulateStudentSelector()
	{
		if (!gradesStudentCombo_) return;
		SendMessageW(gradesStudentCombo_, CB_RESETCONTENT, 0, 0);

		auto students = db_.LoadAll();
		if (students.empty())
		{
			students = store_.Students();
		}

		if (students.empty())
		{
			SendMessageW(gradesStudentCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"No students available"));
			SendMessageW(gradesStudentCombo_, CB_SETCURSEL, 0, 0);
			selectedGradeStudentId_.clear();
			return;
		}

		int selectIndex = 0;
		for (size_t i = 0; i < students.size(); ++i)
		{
			const auto& s = students[i];
			std::wstring display = s.studentId + L" - " + s.fullName;
			if (!s.program.empty()) display += L" (" + s.program + L")";

			SendMessageW(gradesStudentCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(display.c_str()));
			if (!selectedGradeStudentId_.empty() && s.studentId == selectedGradeStudentId_)
			{
				selectIndex = static_cast<int>(i);
			}
		}

		SendMessageW(gradesStudentCombo_, CB_SETCURSEL, selectIndex, 0);
		if (!students.empty())
		{
			selectedGradeStudentId_ = students[selectIndex].studentId;
		}
	}

	void Application::RefreshAdminGradesTable()
	{
		if (!gradesTable_) return;
		ListView_DeleteAllItems(gradesTable_);

		// Determine selected student
		int curSel = static_cast<int>(SendMessageW(gradesStudentCombo_, CB_GETCURSEL, 0, 0));
		if (curSel >= 0)
		{
			wchar_t text[256]{};
			SendMessageW(gradesStudentCombo_, CB_GETLBTEXT, curSel, reinterpret_cast<LPARAM>(text));
			std::wstring val(text);
			size_t dash = val.find(L" - ");
			if (dash != std::wstring::npos)
			{
				selectedGradeStudentId_ = val.substr(0, dash);
			}
		}

		if (selectedGradeStudentId_.empty())
		{
			if (gradesEmptyLabel_)
			{
				SetWindowTextW(gradesEmptyLabel_, L"Please select a student from the dropdown above to view grades.");
				ShowWindow(gradesEmptyLabel_, SW_SHOW);
			}
			SetWindowTextW(gradesStudentInfoLabel_, L"No student selected.");
			SetWindowTextW(gradesGwaSemLabel_, L"0.00");
			SetWindowTextW(gradesGwaYearLabel_, L"0.00");
			SetWindowTextW(gradesGwaCumLabel_, L"0.00");
			SetWindowTextW(gradesTotalUnitsLabel_, L"0.0");
			return;
		}

		// Update student header info
		const StudentRecord* st = db_.FindById(selectedGradeStudentId_);
		if (!st) st = store_.FindStudent(selectedGradeStudentId_);

		if (st)
		{
			std::wstring info = L"Student: " + st->fullName + L"\n" +
				L"ID: " + st->studentId + L"  |  Course: " + st->program + L" (" + st->yearLevel + L")";
			SetWindowTextW(gradesStudentInfoLabel_, info.c_str());
		}
		else
		{
			std::wstring info = L"Student ID: " + selectedGradeStudentId_;
			SetWindowTextW(gradesStudentInfoLabel_, info.c_str());
		}

		// Read filters
		std::wstring semFilter = SelectedComboText(window_, IDC_GRADES_SEM_FILTER);
		std::wstring yrFilter = SelectedComboText(window_, IDC_GRADES_YEAR_FILTER);

		auto filteredGrades = db_.GetGrades(selectedGradeStudentId_, semFilter, yrFilter);
		auto allGrades = db_.GetGrades(selectedGradeStudentId_);

		// Populate ListView
		for (size_t row = 0; row < filteredGrades.size(); ++row)
		{
			const auto& g = filteredGrades[row];
			LVITEMW item{};
			item.mask = LVIF_TEXT | LVIF_PARAM;
			item.iItem = static_cast<int>(row);
			item.iSubItem = 0;
			item.pszText = const_cast<LPWSTR>(g.subjectCode.c_str());
			item.lParam = static_cast<LPARAM>(g.gradeId);
			ListView_InsertItem(gradesTable_, &item);

			ListView_SetItemText(gradesTable_, static_cast<int>(row), 1, const_cast<LPWSTR>(g.subjectName.c_str()));
			std::wstring unitsStr = FormatUnits(g.units);
			ListView_SetItemText(gradesTable_, static_cast<int>(row), 2, const_cast<LPWSTR>(unitsStr.c_str()));
			std::wstring gradeStr = FormatGrade(g.grade);
			ListView_SetItemText(gradesTable_, static_cast<int>(row), 3, const_cast<LPWSTR>(gradeStr.c_str()));
			ListView_SetItemText(gradesTable_, static_cast<int>(row), 4, const_cast<LPWSTR>(g.semester.c_str()));
			ListView_SetItemText(gradesTable_, static_cast<int>(row), 5, const_cast<LPWSTR>(g.academicYear.c_str()));
			std::wstring remarksStr = GradeRemarks(g.grade);
			ListView_SetItemText(gradesTable_, static_cast<int>(row), 6, const_cast<LPWSTR>(remarksStr.c_str()));
		}

		// Calculate GWAs:
		// 1. Semester GWA (based on current semester filter, or latest semester)
		double semUnits = 0.0;
		double semGwa = 0.0;
		if (!semFilter.empty())
		{
			auto semGrades = db_.GetGrades(selectedGradeStudentId_, semFilter, yrFilter);
			semGwa = db_.ComputeGWA(semGrades, semUnits);
		}
		else
		{
			semGwa = db_.ComputeGWA(filteredGrades, semUnits);
		}

		// 2. Academic Year GWA
		double yrUnits = 0.0;
		double yrGwa = 0.0;
		if (!yrFilter.empty())
		{
			auto yrGrades = db_.GetGrades(selectedGradeStudentId_, L"", yrFilter);
			yrGwa = db_.ComputeGWA(yrGrades, yrUnits);
		}
		else
		{
			yrGwa = semGwa;
		}

		// 3. Cumulative GWA & Total Units
		double cumUnits = 0.0;
		double cumGwa = db_.ComputeGWA(allGrades, cumUnits);

		SetWindowTextW(gradesGwaSemLabel_, FormatGrade(semGwa).c_str());
		SetWindowTextW(gradesGwaYearLabel_, FormatGrade(yrGwa).c_str());
		SetWindowTextW(gradesGwaCumLabel_, FormatGrade(cumGwa).c_str());
		SetWindowTextW(gradesTotalUnitsLabel_, FormatUnits(cumUnits).c_str());

		// Empty state handling
		if (gradesEmptyLabel_)
		{
			if (filteredGrades.empty())
			{
				if (allGrades.empty())
					SetWindowTextW(gradesEmptyLabel_, L"No grades recorded for this student yet. Click '+ Add Subject Grade' to add a record.");
				else
					SetWindowTextW(gradesEmptyLabel_, L"No grades match the selected Semester / Academic Year filters.");
				ShowWindow(gradesEmptyLabel_, SW_SHOW);
			}
			else
			{
				ShowWindow(gradesEmptyLabel_, SW_HIDE);
			}
		}
	}

	void Application::RefreshStudentGradesTable()
	{
		if (!studentGradesTable_) return;
		ListView_DeleteAllItems(studentGradesTable_);

		std::wstring studentId = currentAccount_.linkedStudentId;
		if (studentId.empty())
		{
			if (studentGradesEmptyLabel_)
			{
				SetWindowTextW(studentGradesEmptyLabel_, L"Your account is not linked to a verified student record.");
				ShowWindow(studentGradesEmptyLabel_, SW_SHOW);
			}
			return;
		}

		std::wstring semFilter = SelectedComboText(window_, IDC_STUGRADES_SEM_FILTER);
		std::wstring yrFilter = SelectedComboText(window_, IDC_STUGRADES_YEAR_FILTER);

		auto filteredGrades = db_.GetGrades(studentId, semFilter, yrFilter);
		auto allGrades = db_.GetGrades(studentId);

		for (size_t row = 0; row < filteredGrades.size(); ++row)
		{
			const auto& g = filteredGrades[row];
			LVITEMW item{};
			item.mask = LVIF_TEXT;
			item.iItem = static_cast<int>(row);
			item.iSubItem = 0;
			item.pszText = const_cast<LPWSTR>(g.subjectCode.c_str());
			ListView_InsertItem(studentGradesTable_, &item);

			ListView_SetItemText(studentGradesTable_, static_cast<int>(row), 1, const_cast<LPWSTR>(g.subjectName.c_str()));
			std::wstring unitsStr = FormatUnits(g.units);
			ListView_SetItemText(studentGradesTable_, static_cast<int>(row), 2, const_cast<LPWSTR>(unitsStr.c_str()));
			std::wstring gradeStr = FormatGrade(g.grade);
			ListView_SetItemText(studentGradesTable_, static_cast<int>(row), 3, const_cast<LPWSTR>(gradeStr.c_str()));
			ListView_SetItemText(studentGradesTable_, static_cast<int>(row), 4, const_cast<LPWSTR>(g.semester.c_str()));
			ListView_SetItemText(studentGradesTable_, static_cast<int>(row), 5, const_cast<LPWSTR>(g.academicYear.c_str()));
			std::wstring remarksStr = GradeRemarks(g.grade);
			ListView_SetItemText(studentGradesTable_, static_cast<int>(row), 6, const_cast<LPWSTR>(remarksStr.c_str()));
		}

		// Compute GWAs
		double semUnits = 0.0;
		double semGwa = db_.ComputeGWA(filteredGrades, semUnits);

		double yrUnits = 0.0;
		double yrGwa = 0.0;
		if (!yrFilter.empty())
		{
			auto yrGrades = db_.GetGrades(studentId, L"", yrFilter);
			yrGwa = db_.ComputeGWA(yrGrades, yrUnits);
		}
		else
		{
			yrGwa = semGwa;
		}

		double cumUnits = 0.0;
		double cumGwa = db_.ComputeGWA(allGrades, cumUnits);

		SetWindowTextW(stuGradesGwaSemLabel_, FormatGrade(semGwa).c_str());
		SetWindowTextW(stuGradesGwaYearLabel_, FormatGrade(yrGwa).c_str());
		SetWindowTextW(stuGradesGwaCumLabel_, FormatGrade(cumGwa).c_str());
		SetWindowTextW(stuGradesUnitsLabel_, FormatUnits(cumUnits).c_str());

		if (studentGradesEmptyLabel_)
		{
			if (filteredGrades.empty())
			{
				if (allGrades.empty())
					SetWindowTextW(studentGradesEmptyLabel_, L"No academic grades recorded for your student profile yet.");
				else
					SetWindowTextW(studentGradesEmptyLabel_, L"No grades match the selected Semester / Academic Year filters.");
				ShowWindow(studentGradesEmptyLabel_, SW_SHOW);
			}
			else
			{
				ShowWindow(studentGradesEmptyLabel_, SW_HIDE);
			}
		}
	}

	void Application::ShowGradeForm(const GradeRecord* grade)
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_, L"Access denied. Administrator privileges are required.", L"Access Control", MB_ICONWARNING);
			return;
		}

		gradeFormIsEdit_ = (grade != nullptr);
		editingGradeId_ = grade ? grade->gradeId : 0;
		ShowPage(pageGradeForm_);
		ClearGradeForm();

		if (grade)
		{
			SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_TITLE), (L"Edit Grade: " + grade->subjectCode).c_str());
			SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_SUBTITLE), L"Update subject details, credit units, or numerical grade.");
			PopulateGradeForm(*grade);
		}
		else
		{
			SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_TITLE), L"Add Subject Grade");
			SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_SUBTITLE), L"Record subject grade and credit units for the selected student.");

			// Pre-fill Student ID from selected student
			if (!selectedGradeStudentId_.empty())
			{
				SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_ID), selectedGradeStudentId_.c_str());
				const StudentRecord* st = db_.FindById(selectedGradeStudentId_);
				if (!st) st = store_.FindStudent(selectedGradeStudentId_);
				if (st) SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_NAME), st->fullName.c_str());
			}

			// Pre-fill current academic year & 3 units default
			SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_UNITS), L"3.0");
			SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_YEAR), L"2025-2026");
			SendMessageW(GetDlgItem(window_, IDC_GRADEFORM_SEMESTER), CB_SETCURSEL, 1, 0); // 1st Semester default
		}

		SetFocus(GetDlgItem(window_, IDC_GRADEFORM_SUBJ_CODE));
	}

	void Application::ClearGradeForm()
	{
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_ID), L"");
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_NAME), L"");
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_SUBJ_CODE), L"");
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_SUBJ_NAME), L"");
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_UNITS), L"3.0");
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_GRADE), L"");
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_YEAR), L"2025-2026");
		SendMessageW(GetDlgItem(window_, IDC_GRADEFORM_SEMESTER), CB_SETCURSEL, 0, 0);

		EnableWindow(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_ID), !gradeFormIsEdit_);
		SetGradeFormMessage(L"", false);
	}

	void Application::PopulateGradeForm(const GradeRecord& g)
	{
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_ID), g.studentId.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_NAME), g.studentName.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_SUBJ_CODE), g.subjectCode.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_SUBJ_NAME), g.subjectName.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_UNITS), FormatUnits(g.units).c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_GRADE), FormatGrade(g.grade).c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_GRADEFORM_YEAR), g.academicYear.c_str());

		HWND semCombo = GetDlgItem(window_, IDC_GRADEFORM_SEMESTER);
		int count = static_cast<int>(SendMessageW(semCombo, CB_GETCOUNT, 0, 0));
		for (int i = 0; i < count; ++i)
		{
			wchar_t text[128]{};
			SendMessageW(semCombo, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(text));
			if (g.semester == text)
			{
				SendMessageW(semCombo, CB_SETCURSEL, i, 0);
				break;
			}
		}

		EnableWindow(GetDlgItem(window_, IDC_GRADEFORM_STUDENT_ID), FALSE);
	}

	bool Application::ReadGradeForm(GradeRecord& record, std::wstring& error) const
	{
		record.studentId = ControlText(window_, IDC_GRADEFORM_STUDENT_ID);
		record.subjectCode = ControlText(window_, IDC_GRADEFORM_SUBJ_CODE);
		record.subjectName = ControlText(window_, IDC_GRADEFORM_SUBJ_NAME);
		record.semester = SelectedComboText(window_, IDC_GRADEFORM_SEMESTER);
		record.academicYear = ControlText(window_, IDC_GRADEFORM_YEAR);

		std::wstring unitsStr = ControlText(window_, IDC_GRADEFORM_UNITS);
		std::wstring gradeStr = ControlText(window_, IDC_GRADEFORM_GRADE);
		auto parseFiniteNumber = [](const std::wstring& text, double& value)
		{
			try
			{
				size_t consumed = 0;
				value = std::stod(text, &consumed);
				while (consumed < text.size() && iswspace(text[consumed])) ++consumed;
				return consumed == text.size() && std::isfinite(value);
			}
			catch (...) { return false; }
		};

		if (record.studentId.empty()) { error = L"Student ID is required."; return false; }
		if (record.subjectCode.empty()) { error = L"Subject Code is required."; return false; }
		if (record.subjectName.empty()) { error = L"Subject Name / Title is required."; return false; }
		if (unitsStr.empty()) { error = L"Credit Units are required."; return false; }
		if (gradeStr.empty()) { error = L"Numerical Grade is required."; return false; }
		if (record.semester.empty()) { error = L"Please select a Semester."; return false; }
		if (record.academicYear.empty()) { error = L"Academic Year is required (e.g. 2025-2026)."; return false; }

		// Parse units
		if (!parseFiniteNumber(unitsStr, record.units))
		{
			error = L"Enter a valid numerical value for Units (e.g. 3.0).";
			return false;
		}
		if (record.units < 0.5 || record.units > 12.0)
		{
			error = L"Units must be a positive number between 0.5 and 12.0.";
			return false;
		}

		// Parse grade
		if (!parseFiniteNumber(gradeStr, record.grade))
		{
			error = L"Enter a valid numerical grade (e.g. 1.25, 1.50, 2.00, 3.00, 5.00).";
			return false;
		}
		if (record.grade < 1.00 || record.grade > 5.00)
		{
			error = L"Grade must be within the standard collegiate scale: 1.00 (highest) to 5.00 (failed).";
			return false;
		}

		// Validate student exists
		const StudentRecord* st = db_.FindById(record.studentId);
		if (!st) st = store_.FindStudent(record.studentId);
		if (!st)
		{
			error = L"Student ID '" + record.studentId + L"' does not exist in student records.";
			return false;
		}
		record.studentName = st->fullName;

		// Duplicate check
		int64_t excludeId = gradeFormIsEdit_ ? editingGradeId_ : 0;
		if (db_.GradeExists(record.studentId, record.subjectCode, record.semester, record.academicYear, excludeId))
		{
			error = L"A grade record for '" + record.subjectCode + L"' already exists for this student in " + record.semester + L" (" + record.academicYear + L").";
			return false;
		}

		if (gradeFormIsEdit_) record.gradeId = editingGradeId_;
		return true;
	}

	void Application::SetGradeFormMessage(const std::wstring& message, bool error)
	{
		HWND msgCtrl = GetDlgItem(window_, IDC_GRADEFORM_MESSAGE);
		if (!msgCtrl) return;
		SetPropW(msgCtrl, L"DFCAMCLP_IS_ERROR", reinterpret_cast<HANDLE>(static_cast<INT_PTR>(error ? 1 : 0)));
		SetWindowTextW(msgCtrl, message.c_str());
		InvalidateRect(msgCtrl, nullptr, TRUE);
	}

	void Application::HandleGradeSave()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;

		GradeRecord record;
		std::wstring error;
		if (!ReadGradeForm(record, error))
		{
			SetGradeFormMessage(error, true);
			return;
		}

		bool ok = false;
		if (gradeFormIsEdit_)
		{
			ok = db_.UpdateGrade(record, error);
		}
		else
		{
			ok = db_.AddGrade(record, error);
		}

		if (!ok)
		{
			SetGradeFormMessage(error.empty() ? L"Could not save grade entry." : error, true);
		}
		else
		{
			RecordActivity(currentAccount_, gradeFormIsEdit_ ? L"Grade updated" : L"Grade added", L"Grades",
				L"Student ID: " + record.studentId + L"; subject: " + record.subjectCode + L"; term: " + record.semester + L" " + record.academicYear);
			std::wstring msg = L"Grade for " + record.subjectCode + L" (" + record.subjectName + L") saved successfully.";
			MessageBoxW(window_, msg.c_str(), L"Grade Saved", MB_ICONINFORMATION);
			selectedGradeStudentId_ = record.studentId;
			ShowAdminGradesPage();
		}
	}

	void Application::HandleGradeDelete()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;

		int row = ListView_GetNextItem(gradesTable_, -1, LVNI_SELECTED);
		if (row < 0)
		{
			MessageBoxW(window_, L"Please select a grade entry from the table to delete.", L"Delete Grade", MB_ICONINFORMATION);
			return;
		}

		LVITEMW item{};
		item.mask = LVIF_PARAM;
		item.iItem = row;
		item.iSubItem = 0;
		if (!ListView_GetItem(gradesTable_, &item)) return;

		int64_t gradeId = static_cast<int64_t>(item.lParam);
		wchar_t subjCode[128]{}, subjName[256]{}, gradeStr[64]{};
		ListView_GetItemText(gradesTable_, row, 0, subjCode, 128);
		ListView_GetItemText(gradesTable_, row, 1, subjName, 256);
		ListView_GetItemText(gradesTable_, row, 3, gradeStr, 64);

		std::wstring prompt = L"Are you sure you want to permanently delete this grade entry?\n\n"
			L"  Subject: " + std::wstring(subjCode) + L" - " + std::wstring(subjName) + L"\n"
			L"  Grade: " + std::wstring(gradeStr) + L"\n"
			L"  Student ID: " + selectedGradeStudentId_ + L"\n\n"
			L"This action cannot be undone and will automatically recalculate the student's GWA.";

		if (MessageBoxW(window_, prompt.c_str(), L"Confirm Grade Deletion", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
		{
			std::wstring error;
			if (!db_.DeleteGrade(gradeId, error))
			{
				MessageBoxW(window_, error.c_str(), L"Delete Failed", MB_ICONERROR);
			}
			else
			{
				RecordActivity(currentAccount_, L"Grade deleted", L"Grades",
					L"Student ID: " + selectedGradeStudentId_ + L"; subject: " + std::wstring(subjCode) + L"; grade: " + gradeStr);
				RefreshAdminGradesTable();
			}
		}
	}
}

