// Phase6Attendance.cpp
// DFCAMCLP - Phase 6: Attendance Monitoring System
// Provides Admin attendance recording/management and Student attendance view.

#include "Phase1App.h"

#include <commctrl.h>
#include <algorithm>
#include <cwctype>
#include <sstream>
#include <iomanip>

namespace dfcamclp
{
	// -------------------------------------------------------------------------
	// File-local helpers (mirror Phase5's pattern)
	// -------------------------------------------------------------------------
	namespace
	{
		static void A_SetPage(HWND ctrl, HWND page)
		{
			SetPropW(ctrl, L"DFCAMCLP_PAGE", page);
		}

		static HWND A_Label(HWND parent, HWND page, int id,
			const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			A_SetPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		static HWND A_Button(HWND parent, HWND page, int id,
			const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"BUTTON", text,
				WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			A_SetPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		static HWND A_Edit(HWND parent, HWND page, int id,
			int x, int y, int w, int h, HFONT font, bool multiline = false)
		{
			DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL;
			if (multiline) style |= ES_MULTILINE | ES_AUTOVSCROLL;
			HWND c = CreateWindowExW(0, L"EDIT", L"", style,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			A_SetPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		static HWND A_Combo(HWND parent, HWND page, int id,
			int x, int y, int w, HFONT font,
			const std::vector<std::wstring>& items, bool editable = false)
		{
			DWORD style = WS_CHILD | WS_VISIBLE | WS_VSCROLL |
				(editable ? CBS_DROPDOWN : CBS_DROPDOWNLIST);
			HWND c = CreateWindowExW(0, WC_COMBOBOXW, L"", style,
				x, y, w, 240, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			A_SetPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			for (const auto& item : items)
				SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
			SendMessageW(c, CB_SETCURSEL, 0, 0);
			return c;
		}

		static HWND A_ListView(HWND parent, HWND page, int id,
			int x, int y, int w, int h,
			const wchar_t* const* cols, const int* widths, int colCount)
		{
			HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
				WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			A_SetPage(lv, page);
			ListView_SetExtendedListViewStyle(lv,
				LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
			for (int i = 0; i < colCount; ++i)
			{
				LVCOLUMNW col{};
				col.mask    = LVCF_TEXT | LVCF_WIDTH;
				col.cx      = widths[i];
				col.pszText = const_cast<LPWSTR>(cols[i]);
				ListView_InsertColumn(lv, i, &col);
			}
			return lv;
		}

		static std::wstring A_ComboText(HWND parent, int id)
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
			if (v.rfind(L"All", 0) == 0 || v.rfind(L"Select", 0) == 0 ||
				v == L"-- Select Status --")
				return {};
			return v;
		}

		// Get today's date as YYYY-MM-DD
		static std::wstring TodayDate()
		{
			SYSTEMTIME st{};
			GetLocalTime(&st);
			wchar_t buf[16]{};
			swprintf_s(buf, L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
			return buf;
		}

		// Get current time as HH:MM
		static std::wstring CurrentTime()
		{
			SYSTEMTIME st{};
			GetLocalTime(&st);
			wchar_t buf[8]{};
			swprintf_s(buf, L"%02d:%02d", st.wHour, st.wMinute);
			return buf;
		}

		// Validate HH:MM format
		static bool IsValidTime(const std::wstring& t)
		{
			if (t.empty()) return true; // optional
			if (t.size() != 5 || t[2] != L':') return false;
			bool ok = true;
			for (int i : {0, 1, 3, 4}) ok = ok && iswdigit(t[i]);
			if (!ok) return false;
			int h = _wtoi(t.substr(0, 2).c_str());
			int m = _wtoi(t.substr(3, 2).c_str());
			return h >= 0 && h <= 23 && m >= 0 && m <= 59;
		}

		// Validate YYYY-MM-DD format
		static bool IsValidDateStr(const std::wstring& d)
		{
			if (d.size() != 10 || d[4] != L'-' || d[7] != L'-') return false;
			bool ok = true;
			for (int i : {0, 1, 2, 3, 5, 6, 8, 9}) ok = ok && iswdigit(d[i]);
			if (!ok) return false;
			int y = _wtoi(d.substr(0, 4).c_str());
			int mo = _wtoi(d.substr(5, 2).c_str());
			int day = _wtoi(d.substr(8, 2).c_str());
			if (y < 2000 || y > 2099 || mo < 1 || mo > 12) return false;
			static constexpr int daysPerMonth[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
			int maxDay = daysPerMonth[mo - 1];
			bool leapYear = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
			if (mo == 2 && leapYear) maxDay = 29;
			return day >= 1 && day <= maxDay;
		}

	} // anonymous namespace

	// =========================================================================
	// PART 1 — Admin Attendance Page
	// =========================================================================
	void Application::BuildAdminAttendancePage(HWND parent)
	{
		// --- Title ---
		A_Label(window_, parent, 5001,
			L"Attendance Monitoring", 260, 30, 520, 38, titleFont_);
		A_Label(window_, parent, 5002,
			L"Record, manage, and monitor student attendance using the student record database.",
			260, 72, 760, 24, regularFont_);

		// --- Toolbar row 1: Search ---
		attendSearchEdit_ = A_Edit(window_, parent, IDC_ATTEND_SEARCH, 260, 108, 220, 30, regularFont_);
		A_Button(window_, parent, IDC_ATTEND_SEARCH_BTN,  L"Search",        486, 108, 70, 30, regularFont_);
		A_Button(window_, parent, IDC_ATTEND_CLEAR_SEARCH, L"Clear",         562, 108, 60, 30, regularFont_);

		// --- Filters ---
		attendDateFilter_ = A_Edit(window_, parent, IDC_ATTEND_DATE_FILTER, 630, 108, 110, 30, regularFont_);
		SetWindowTextW(attendDateFilter_, L"All Dates");

		attendCourseFilter_ = A_Combo(window_, parent, IDC_ATTEND_COURSE_FILTER,
			748, 108, 110, regularFont_,
			{ L"All Courses", L"BSIS", L"BSIT", L"BSCS", L"BA", L"HRM",
			  L"ENGINEERING", L"EDUC", L"CRIMINOLOGY", L"NURSING", L"FA" });

		attendYearFilter_ = A_Combo(window_, parent, IDC_ATTEND_YEAR_FILTER,
			864, 108, 100, regularFont_,
			{ L"All Years", L"1st Year", L"2nd Year", L"3rd Year", L"4th Year" });

		attendStatusFilter_ = A_Combo(window_, parent, IDC_ATTEND_STATUS_FILTER,
			970, 108, 100, regularFont_,
			{ L"All Status", L"Present", L"Late", L"Absent", L"Excused" });

		A_Button(window_, parent, IDC_ATTEND_RESET_FILTERS, L"Reset", 1076, 108, 60, 30, regularFont_);

		// --- Summary cards (y=148 to y=218) ---
		A_Label(window_, parent, 5003, L"Total Students",   272, 153, 150, 16, regularFont_);
		attendStatTotal_   = A_Label(window_, parent, IDC_ATTEND_STAT_TOTAL,   L"0", 272, 171, 150, 36, headerFont_);

		A_Label(window_, parent, 5004, L"Present Today",    488, 153, 150, 16, regularFont_);
		attendStatPresent_ = A_Label(window_, parent, IDC_ATTEND_STAT_PRESENT, L"0", 488, 171, 150, 36, headerFont_);

		A_Label(window_, parent, 5005, L"Late Today",       700, 153, 150, 16, regularFont_);
		attendStatLate_    = A_Label(window_, parent, IDC_ATTEND_STAT_LATE,    L"0", 700, 171, 150, 36, headerFont_);

		A_Label(window_, parent, 5006, L"Absent Today",     910, 153, 160, 16, regularFont_);
		attendStatAbsent_  = A_Label(window_, parent, IDC_ATTEND_STAT_ABSENT,  L"0", 910, 171, 160, 36, headerFont_);

		A_Label(window_, parent, 5007, L"Attendance Rate",  1070, 153, 100, 16, regularFont_);
		attendStatRate_    = A_Label(window_, parent, IDC_ATTEND_STAT_RATE,  L"0.00%", 1070, 171, 100, 36, headerFont_);

		// --- Action Buttons ---
		A_Button(window_, parent, IDC_ATTEND_ADD_BTN,    L"+ Record Attendance", 260, 224, 155, 32, mediumFont_);
		A_Button(window_, parent, IDC_ATTEND_EDIT_BTN,   L"Edit",                420, 224, 65,  32, regularFont_);
		A_Button(window_, parent, IDC_ATTEND_DELETE_BTN, L"Delete",              491, 224, 65,  32, regularFont_);

		// --- Attendance Table (y=262 to y=665) ---
		const wchar_t* cols[] = {
			L"Student ID", L"Student Name", L"Course", L"Year",
			L"Date", L"Time In", L"Time Out", L"Status", L"Remarks"
		};
		const int widths[] = { 90, 160, 80, 65, 90, 65, 65, 70, 115 };

		attendTable_ = A_ListView(window_, parent, IDC_ATTEND_TABLE,
			260, 262, 912, 395, cols, widths, 9);

		attendEmptyLabel_ = A_Label(window_, parent, IDC_ATTEND_EMPTY_LABEL,
			L"No attendance records found. Use '+ Record Attendance' to add records.",
			300, 450, 840, 30, mediumFont_);
		ShowWindow(attendEmptyLabel_, SW_HIDE);
	}

	// =========================================================================
	// PART 2 — Attendance Entry Form Page
	// =========================================================================
	void Application::BuildAttendanceFormPage(HWND parent)
	{
		A_Label(window_, parent, 5101, L"Attendance Entry", 265, 30, 400, 38, titleFont_);
		A_Label(window_, parent, 5102, L"Record or update a student attendance entry.", 265, 72, 500, 24, regularFont_);

		// --- Left Card (Student Info) ---
		A_Label(window_, parent, 5103, L"Student Selection",   275, 118, 380, 20, mediumFont_);
		A_Label(window_, parent, 5104, L"Select Student",      275, 145, 380, 18, regularFont_);
		A_Combo(window_, parent, IDC_ATTENDFORM_STUDENT_COMBO, 275, 165, 390, regularFont_, { L"-- Select Student --" });

		A_Label(window_, parent, 5105, L"Student Name",        275, 210, 380, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_STUDENT_NAME,   275, 230, 390, 30, regularFont_);

		A_Label(window_, parent, 5106, L"Course / Program",    275, 272, 185, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_COURSE,         275, 292, 185, 30, regularFont_);

		A_Label(window_, parent, 5107, L"Year Level",          475, 272, 185, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_YEAR,           475, 292, 185, 30, regularFont_);

		A_Label(window_, parent, 5108, L"Section",             275, 334, 185, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_SECTION,        275, 354, 185, 30, regularFont_);

		// Auto-fill notice
		A_Label(window_, parent, 5109,
			L"Student name, course, year level, and section are auto-filled when a student is selected.",
			275, 400, 390, 36, regularFont_);

		// --- Right Card (Attendance Info) ---
		A_Label(window_, parent, 5110, L"Attendance Details",  720, 118, 380, 20, mediumFont_);

		A_Label(window_, parent, 5111, L"Attendance Date (YYYY-MM-DD)", 720, 145, 380, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_DATE,           720, 165, 200, 30, regularFont_);
		A_Button(window_, parent, 5120, L"Today",              928, 165, 65,  30, regularFont_);

		A_Label(window_, parent, 5112, L"Time In (HH:MM)",     720, 210, 185, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_TIMEIN,         720, 230, 185, 30, regularFont_);
		A_Button(window_, parent, 5121, L"Now",                913, 230, 60,  30, regularFont_);

		A_Label(window_, parent, 5113, L"Time Out (HH:MM)",    720, 272, 185, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_TIMEOUT,        720, 292, 185, 30, regularFont_);
		A_Button(window_, parent, 5122, L"Now",                913, 292, 60,  30, regularFont_);

		A_Label(window_, parent, 5114, L"Attendance Status",   720, 334, 380, 18, regularFont_);
		A_Combo(window_, parent, IDC_ATTENDFORM_STATUS, 720, 354, 260, regularFont_,
			{ L"Present", L"Late", L"Absent", L"Excused" });

		A_Label(window_, parent, 5115, L"Remarks (optional)",  720, 400, 380, 18, regularFont_);
		A_Edit(window_, parent, IDC_ATTENDFORM_REMARKS,        720, 420, 440, 55, regularFont_, true);

		// --- Message & Buttons ---
		A_Label(window_, parent, IDC_ATTENDFORM_MESSAGE, L"", 265, 490, 740, 24, regularFont_);
		A_Button(window_, parent, IDC_ATTENDFORM_SAVE,   L"Save Attendance", 265, 520, 155, 38, mediumFont_);
		A_Button(window_, parent, IDC_ATTENDFORM_CANCEL, L"Cancel",          428, 520, 90,  38, regularFont_);
	}

	// =========================================================================
	// PART 3 — Student Attendance View Page
	// =========================================================================
	void Application::BuildStudentAttendancePage(HWND parent)
	{
		A_Label(window_, parent, 5201, L"My Attendance",      260, 30, 400, 38, titleFont_);
		A_Label(window_, parent, 5202,
			L"Your personal attendance records. Only your records are visible here.",
			260, 72, 760, 24, regularFont_);

		// --- Summary Cards ---
		A_Label(window_, parent, 5203, L"Present Days",      272, 108, 140, 16, regularFont_);
		stuAttendPresent_ = A_Label(window_, parent, IDC_STUATTEND_STAT_PRESENT, L"0", 272, 126, 140, 34, headerFont_);

		A_Label(window_, parent, 5204, L"Late Days",         440, 108, 140, 16, regularFont_);
		stuAttendLate_    = A_Label(window_, parent, IDC_STUATTEND_STAT_LATE,    L"0", 440, 126, 140, 34, headerFont_);

		A_Label(window_, parent, 5205, L"Absent Days",       608, 108, 140, 16, regularFont_);
		stuAttendAbsent_  = A_Label(window_, parent, IDC_STUATTEND_STAT_ABSENT,  L"0", 608, 126, 140, 34, headerFont_);

		A_Label(window_, parent, 5206, L"Excused Days",      776, 108, 140, 16, regularFont_);
		stuAttendExcused_ = A_Label(window_, parent, IDC_STUATTEND_STAT_EXCUSED, L"0", 776, 126, 140, 34, headerFont_);

		A_Label(window_, parent, 5207, L"Attendance %",      944, 108, 160, 16, regularFont_);
		stuAttendPctLabel_= A_Label(window_, parent, IDC_STUATTEND_STAT_PCT,  L"0.00%", 944, 126, 160, 34, headerFont_);

		// --- Date filter ---
		A_Label(window_, parent, 5208, L"Filter by Date (YYYY-MM-DD):", 260, 174, 240, 20, regularFont_);
		stuAttendDateFilter_ = A_Edit(window_, parent, IDC_STUATTEND_DATE_FILTER, 500, 170, 130, 28, regularFont_);
		A_Button(window_, parent, IDC_STUATTEND_CLEAR, L"Clear Filter", 638, 170, 100, 28, regularFont_);

		// --- Table ---
		const wchar_t* cols[] = {
			L"Date", L"Time In", L"Time Out", L"Status", L"Remarks"
		};
		const int widths[] = { 110, 80, 80, 90, 280 };

		stuAttendTable_ = A_ListView(window_, parent, IDC_STUATTEND_TABLE,
			260, 206, 910, 440, cols, widths, 5);

		stuAttendEmpty_ = A_Label(window_, parent, IDC_STUATTEND_EMPTY_LABEL,
			L"No attendance records found for your account.",
			300, 400, 840, 28, mediumFont_);
		ShowWindow(stuAttendEmpty_, SW_HIDE);
	}

	// =========================================================================
	// Navigation
	// =========================================================================
	void Application::ShowAdminAttendancePage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_,
				L"Access denied. Administrator privileges are required for Attendance Management.",
				L"Access Control", MB_ICONWARNING);
			return;
		}
		ShowPage(pageAttendance_);
		RefreshAttendanceSummaryCards();
		RefreshAttendanceTable();
	}

	void Application::ShowStudentAttendancePage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Student)
			return;
		ShowPage(pageStudentAttend_);
		RefreshStudentAttendanceTable();
	}

	// =========================================================================
	// Summary Cards
	// =========================================================================
	void Application::RefreshAttendanceSummaryCards()
	{
		std::wstring today = TodayDate();
		auto todaySummary = db_.GetAttendanceSummary(L"", today, today);
		int totalStudents = db_.CountAll();

		wchar_t buf[64]{};
		swprintf_s(buf, L"%d", totalStudents);
		SetWindowTextW(attendStatTotal_, buf);

		swprintf_s(buf, L"%d", todaySummary.presentDays);
		SetWindowTextW(attendStatPresent_, buf);

		swprintf_s(buf, L"%d", todaySummary.lateDays);
		SetWindowTextW(attendStatLate_, buf);

		swprintf_s(buf, L"%d", todaySummary.absentDays);
		SetWindowTextW(attendStatAbsent_, buf);

		double rate = todaySummary.attendancePct;
		swprintf_s(buf, L"%.2f%%", rate);
		SetWindowTextW(attendStatRate_, buf);
	}

	// =========================================================================
	// Admin Attendance Table Refresh
	// =========================================================================
	void Application::RefreshAttendanceTable()
	{
		if (!attendTable_) return;

		// Read current filters
		wchar_t searchBuf[256]{};
		if (attendSearchEdit_)
			GetWindowTextW(attendSearchEdit_, searchBuf, 256);

		wchar_t dateBuf[32]{};
		if (attendDateFilter_)
			GetWindowTextW(attendDateFilter_, dateBuf, 32);

		std::wstring search   = searchBuf;
		std::wstring date     = dateBuf;
		while (!search.empty() && iswspace(search.front())) search.erase(search.begin());
		while (!search.empty() && iswspace(search.back())) search.pop_back();
		while (!date.empty() && iswspace(date.front())) date.erase(date.begin());
		while (!date.empty() && iswspace(date.back())) date.pop_back();
		std::wstring course   = A_ComboText(window_, IDC_ATTEND_COURSE_FILTER);
		std::wstring yearLvl  = A_ComboText(window_, IDC_ATTEND_YEAR_FILTER);
		std::wstring status   = A_ComboText(window_, IDC_ATTEND_STATUS_FILTER);

		// Normalize "today" placeholder
		if (date == L"All" || date == L"All Dates") date.clear();

		auto records = db_.GetAttendance(L"", date, course, yearLvl, status, search);

		ListView_DeleteAllItems(attendTable_);

		for (int i = 0; i < static_cast<int>(records.size()); ++i)
		{
			const auto& r = records[i];
			LVITEMW item{};
			item.mask    = LVIF_TEXT | LVIF_PARAM;
			item.iItem   = i;
			item.lParam  = static_cast<LPARAM>(r.attendanceId);
			item.pszText = const_cast<LPWSTR>(r.studentId.c_str());
			ListView_InsertItem(attendTable_, &item);

			ListView_SetItemText(attendTable_, i, 1, const_cast<LPWSTR>(r.studentName.c_str()));
			ListView_SetItemText(attendTable_, i, 2, const_cast<LPWSTR>(r.course.c_str()));
			ListView_SetItemText(attendTable_, i, 3, const_cast<LPWSTR>(r.yearLevel.c_str()));
			ListView_SetItemText(attendTable_, i, 4, const_cast<LPWSTR>(r.attendanceDate.c_str()));
			ListView_SetItemText(attendTable_, i, 5, const_cast<LPWSTR>(r.timeIn.c_str()));
			ListView_SetItemText(attendTable_, i, 6, const_cast<LPWSTR>(r.timeOut.c_str()));
			ListView_SetItemText(attendTable_, i, 7, const_cast<LPWSTR>(r.status.c_str()));
			ListView_SetItemText(attendTable_, i, 8, const_cast<LPWSTR>(r.remarks.c_str()));
		}

		if (attendEmptyLabel_)
			ShowWindow(attendEmptyLabel_, records.empty() ? SW_SHOW : SW_HIDE);
	}

	// =========================================================================
	// Student Attendance Table Refresh
	// =========================================================================
	void Application::RefreshStudentAttendanceTable()
	{
		if (!stuAttendTable_ || !hasCurrentAccount_) return;

		std::wstring studentId = currentAccount_.linkedStudentId;
		if (studentId.empty()) return;

		wchar_t dateBuf[32]{};
		if (stuAttendDateFilter_)
			GetWindowTextW(stuAttendDateFilter_, dateBuf, 32);
		std::wstring dateFilter = dateBuf;

		auto records = db_.GetAttendance(studentId, dateFilter);

		ListView_DeleteAllItems(stuAttendTable_);

		for (int i = 0; i < static_cast<int>(records.size()); ++i)
		{
			const auto& r = records[i];
			LVITEMW item{};
			item.mask    = LVIF_TEXT;
			item.iItem   = i;
			item.pszText = const_cast<LPWSTR>(r.attendanceDate.c_str());
			ListView_InsertItem(stuAttendTable_, &item);
			ListView_SetItemText(stuAttendTable_, i, 1, const_cast<LPWSTR>(r.timeIn.c_str()));
			ListView_SetItemText(stuAttendTable_, i, 2, const_cast<LPWSTR>(r.timeOut.c_str()));
			ListView_SetItemText(stuAttendTable_, i, 3, const_cast<LPWSTR>(r.status.c_str()));
			ListView_SetItemText(stuAttendTable_, i, 4, const_cast<LPWSTR>(r.remarks.c_str()));
		}

		if (stuAttendEmpty_)
			ShowWindow(stuAttendEmpty_, records.empty() ? SW_SHOW : SW_HIDE);

		// Summary cards
		auto summary = db_.GetAttendanceSummary(studentId);
		wchar_t buf[32]{};
		swprintf_s(buf, L"%d", summary.presentDays);  SetWindowTextW(stuAttendPresent_, buf);
		swprintf_s(buf, L"%d", summary.lateDays);     SetWindowTextW(stuAttendLate_,    buf);
		swprintf_s(buf, L"%d", summary.absentDays);   SetWindowTextW(stuAttendAbsent_,  buf);
		swprintf_s(buf, L"%d", summary.excusedDays);  SetWindowTextW(stuAttendExcused_, buf);
		swprintf_s(buf, L"%.2f%%", summary.attendancePct); SetWindowTextW(stuAttendPctLabel_, buf);
	}

	// =========================================================================
	// Attendance Form
	// =========================================================================
	void Application::ShowAttendanceForm(const AttendanceRecord* record)
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;

		editingAttendId_  = record ? record->attendanceId : 0;
		attendFormIsEdit_ = record != nullptr;

		ShowPage(pageAttendForm_);
		ClearAttendanceForm();

		// Populate student dropdown
		HWND combo = GetDlgItem(window_, IDC_ATTENDFORM_STUDENT_COMBO);
		if (combo)
		{
			SendMessageW(combo, CB_RESETCONTENT, 0, 0);
			SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"-- Select Student --"));

			auto students = db_.LoadAll();
			for (const auto& legacy : store_.Students())
				if (std::none_of(students.begin(), students.end(), [&](const StudentRecord& saved) { return saved.studentId == legacy.studentId; }))
				{
					std::wstring syncError;
					if (db_.InsertOrReplace(legacy, syncError)) students.push_back(legacy);
				}
			for (const auto& s : students)
			{
				std::wstring label = s.studentId + L" - " + s.fullName;
				SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
			}
			SendMessageW(combo, CB_SETCURSEL, 0, 0);
		}

		// Set default date/time
		if (record)
		{
			PopulateAttendanceForm(*record);
		}
		else
		{
			SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_DATE), TodayDate().c_str());
			SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_TIMEIN), CurrentTime().c_str());
		}

		// Update title
		SetWindowTextW(GetDlgItem(window_, 5101),
			attendFormIsEdit_ ? L"Edit Attendance Record" : L"Record Attendance");
	}

	void Application::PopulateAttendanceForm(const AttendanceRecord& r)
	{
		// Select student in combo
		HWND combo = GetDlgItem(window_, IDC_ATTENDFORM_STUDENT_COMBO);
		if (combo)
		{
			int count = static_cast<int>(SendMessageW(combo, CB_GETCOUNT, 0, 0));
			for (int i = 0; i < count; ++i)
			{
				wchar_t buf[256]{};
				SendMessageW(combo, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(buf));
				std::wstring item = buf;
				if (item.rfind(r.studentId, 0) == 0)
				{
					SendMessageW(combo, CB_SETCURSEL, i, 0);
					break;
				}
			}
		}

		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_STUDENT_NAME), r.studentName.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_COURSE),       r.course.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_YEAR),         r.yearLevel.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_SECTION),      r.section.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_DATE),         r.attendanceDate.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_TIMEIN),       r.timeIn.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_TIMEOUT),      r.timeOut.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_REMARKS),      r.remarks.c_str());

		// Status combo
		HWND statusCombo = GetDlgItem(window_, IDC_ATTENDFORM_STATUS);
		if (statusCombo)
		{
			const wchar_t* statuses[] = { L"Present", L"Late", L"Absent", L"Excused" };
			for (int i = 0; i < 4; ++i)
			{
				if (r.status == statuses[i])
				{
					SendMessageW(statusCombo, CB_SETCURSEL, i, 0);
					break;
				}
			}
		}
	}

	void Application::ClearAttendanceForm()
	{
		const int edits[] = {
			IDC_ATTENDFORM_STUDENT_NAME, IDC_ATTENDFORM_COURSE,
			IDC_ATTENDFORM_YEAR,         IDC_ATTENDFORM_SECTION,
			IDC_ATTENDFORM_DATE,         IDC_ATTENDFORM_TIMEIN,
			IDC_ATTENDFORM_TIMEOUT,      IDC_ATTENDFORM_REMARKS,
			IDC_ATTENDFORM_MESSAGE
		};
		for (int id : edits)
		{
			HWND c = GetDlgItem(window_, id);
			if (c) SetWindowTextW(c, L"");
		}
		HWND statusCombo = GetDlgItem(window_, IDC_ATTENDFORM_STATUS);
		if (statusCombo) SendMessageW(statusCombo, CB_SETCURSEL, 0, 0);
	}

	void Application::SetAttendanceFormMessage(const std::wstring& message, bool isError)
	{
		HWND c = GetDlgItem(window_, IDC_ATTENDFORM_MESSAGE);
		if (!c) return;
		SetWindowTextW(c, message.c_str());
		SetPropW(c, L"DFCAMCLP_IS_ERROR", isError
			? reinterpret_cast<HANDLE>(static_cast<INT_PTR>(1))
			: nullptr);
		InvalidateRect(c, nullptr, TRUE);
	}

	bool Application::ReadAttendanceForm(AttendanceRecord& r, std::wstring& error) const
	{
		// Student
		HWND combo = GetDlgItem(window_, IDC_ATTENDFORM_STUDENT_COMBO);
		int sel = combo ? static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0)) : -1;
		if (sel <= 0)
		{
			error = L"Please select a student from the dropdown list."; return false;
		}
		wchar_t buf[256]{};
		SendMessageW(combo, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(buf));
		std::wstring item = buf;
		size_t dash = item.find(L" - ");
		r.studentId   = (dash != std::wstring::npos) ? item.substr(0, dash) : item;
		r.studentName = (dash != std::wstring::npos) ? item.substr(dash + 3) : item;

		// Auto-fill course/year/section from DB record
		const StudentRecord* st = db_.FindById(r.studentId);
		if (!st) st = store_.FindStudent(r.studentId);
		if (st)
		{
			r.course    = st->program;
			r.yearLevel = st->yearLevel;
			r.section   = st->section;
		}

		// Date
		wchar_t dateBuf[32]{};
		GetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_DATE), dateBuf, 32);
		r.attendanceDate = dateBuf;
		if (r.attendanceDate.empty())       { error = L"Attendance date is required."; return false; }
		if (!IsValidDateStr(r.attendanceDate)) { error = L"Date must be in YYYY-MM-DD format."; return false; }

		// Time In / Out
		wchar_t timeBuf[16]{};
		GetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_TIMEIN), timeBuf, 16);
		r.timeIn = timeBuf;
		if (!IsValidTime(r.timeIn)) { error = L"Time In must be in HH:MM format (e.g. 08:00)."; return false; }

		GetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_TIMEOUT), timeBuf, 16);
		r.timeOut = timeBuf;
		if (!IsValidTime(r.timeOut)) { error = L"Time Out must be in HH:MM format (e.g. 17:00)."; return false; }

		// Status
		r.status = A_ComboText(window_, IDC_ATTENDFORM_STATUS);
		if (r.status.empty())
		{
			// Fall back to index-based read
			HWND sc = GetDlgItem(window_, IDC_ATTENDFORM_STATUS);
			int idx = sc ? static_cast<int>(SendMessageW(sc, CB_GETCURSEL, 0, 0)) : 0;
			const wchar_t* statuses[] = { L"Present", L"Late", L"Absent", L"Excused" };
			r.status = statuses[idx < 4 ? idx : 0];
		}

		// Remarks
		wchar_t remBuf[512]{};
		GetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_REMARKS), remBuf, 512);
		r.remarks = remBuf;

		r.attendanceId = editingAttendId_;
		return true;
	}

	void Application::HandleAttendanceSave()
	{
		AttendanceRecord r{};
		std::wstring error;
		if (!ReadAttendanceForm(r, error))
		{
			SetAttendanceFormMessage(error, true); return;
		}

		// Duplicate check
		if (db_.AttendanceExists(r.studentId, r.attendanceDate, attendFormIsEdit_ ? editingAttendId_ : 0))
		{
			SetAttendanceFormMessage(
				L"An attendance record for this student already exists on " + r.attendanceDate +
				L". Edit the existing record instead.", true);
			return;
		}

		std::wstring dbError;
		bool ok = attendFormIsEdit_
			? db_.UpdateAttendance(r, dbError)
			: db_.AddAttendance(r, dbError);

		if (!ok)
		{
			SetAttendanceFormMessage(L"Database error: " + dbError, true); return;
		}
		RecordActivity(currentAccount_, attendFormIsEdit_ ? L"Attendance updated" : L"Attendance recorded", L"Attendance",
			L"Student ID: " + r.studentId + L"; date: " + r.attendanceDate + L"; status: " + r.status);

		ShowAdminAttendancePage();
	}

	void Application::HandleAttendanceDelete()
	{
		if (!attendTable_) return;

		int row = ListView_GetNextItem(attendTable_, -1, LVNI_SELECTED);
		if (row < 0)
		{
			MessageBoxW(window_,
				L"Please select an attendance record from the table to delete.",
				L"Delete Attendance", MB_ICONINFORMATION);
			return;
		}

		LVITEMW item{};
		item.mask  = LVIF_PARAM;
		item.iItem = row;
		if (!ListView_GetItem(attendTable_, &item)) return;

		int64_t id = static_cast<int64_t>(item.lParam);

		wchar_t nameBuf[256]{};
		ListView_GetItemText(attendTable_, row, 1, nameBuf, 256);
		wchar_t dateBuf[32]{};
		ListView_GetItemText(attendTable_, row, 4, dateBuf, 32);

		std::wstring prompt = L"Are you sure you want to permanently delete the attendance record for:\n\n";
		prompt += L"  Student: "; prompt += nameBuf;
		prompt += L"\n  Date: "; prompt += dateBuf;
		prompt += L"\n\nThis action cannot be undone.";

		if (MessageBoxW(window_, prompt.c_str(), L"Confirm Deletion",
			MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
		{
			std::wstring dbError;
			if (!db_.DeleteAttendance(id, dbError))
			{
				MessageBoxW(window_, (L"Delete failed: " + dbError).c_str(),
					L"Delete Error", MB_ICONERROR);
			}
			else
			{
				RecordActivity(currentAccount_, L"Attendance deleted", L"Attendance", L"Log ID: " + std::to_wstring(id));
				RefreshAttendanceSummaryCards();
				RefreshAttendanceTable();
			}
		}
	}

} // namespace dfcamclp

