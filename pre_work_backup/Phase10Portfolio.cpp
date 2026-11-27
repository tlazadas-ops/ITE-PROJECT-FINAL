// DFCAMCLP - Phase 10: Student portfolio and achievement management
#include "Phase1App.h"

#include <commctrl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cwchar>
#include <string>
#include <vector>

using namespace Gdiplus;

namespace dfcamclp
{
	namespace
	{
		void PF_SetPage(HWND c, HWND page) { SetPropW(c, L"DFCAMCLP_PAGE", page); }
		HWND PF_Label(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h, owner,
				reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			PF_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND PF_Button(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, y, w, h, owner,
				reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			PF_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND PF_Edit(HWND owner, HWND page, int id, int x, int y, int w, int h, HFONT font, bool multiline = false)
		{
			DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | (multiline ? (ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL) : ES_AUTOHSCROLL);
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", style, x, y, w, h, owner,
				reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			PF_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND PF_Table(HWND owner, HWND page, int id, int x, int y, int w, int h,
			const std::vector<std::pair<const wchar_t*, int>>& columns, HFONT font)
		{
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
				x, y, w, h, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			PF_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			ListView_SetExtendedListViewStyle(c, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
			for (int i = 0; i < static_cast<int>(columns.size()); ++i)
			{
				LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH; col.pszText = const_cast<LPWSTR>(columns[i].first); col.cx = columns[i].second;
				ListView_InsertColumn(c, i, &col);
			}
			return c;
		}
		std::wstring PF_Text(HWND owner, int id)
		{
			HWND c = GetDlgItem(owner, id); if (!c) return {};
			int n = GetWindowTextLengthW(c); std::wstring value(static_cast<size_t>(n) + 1, L'\0');
			GetWindowTextW(c, value.data(), n + 1); value.resize(n);
			while (!value.empty() && iswspace(value.front())) value.erase(value.begin());
			while (!value.empty() && iswspace(value.back())) value.pop_back();
			return value;
		}
		std::wstring PF_FormatDouble(double value, int precision = 2)
		{
			wchar_t buf[64]{}; swprintf_s(buf, L"%.*f", precision, value); return buf;
		}
		HBITMAP PF_ProfileBitmap(const StudentRecord& student, int width, int height)
		{
			Bitmap bitmap(width, height, PixelFormat32bppARGB);
			Graphics g(&bitmap); g.SetSmoothingMode(SmoothingModeAntiAlias); g.Clear(Color(255, 241, 245, 249));
			if (!student.profilePicturePath.empty())
			{
				Image image(student.profilePicturePath.c_str());
				if (image.GetLastStatus() == Ok)
				{
					REAL scale = (std::min)(static_cast<REAL>(width) / image.GetWidth(), static_cast<REAL>(height) / image.GetHeight());
					REAL dw = image.GetWidth() * scale, dh = image.GetHeight() * scale;
					g.DrawImage(&image, RectF((width-dw)/2, (height-dh)/2, dw, dh));
					HBITMAP result = nullptr; bitmap.GetHBITMAP(Color(255,255,255), &result); return result;
				}
			}
			SolidBrush blue(Color(255, 37, 99, 235)); g.FillEllipse(&blue, width * 0.28f, height * 0.16f, width * 0.44f, height * 0.44f);
			g.FillEllipse(&blue, width * 0.14f, height * 0.62f, width * 0.72f, height * 0.55f);
			HBITMAP result = nullptr; bitmap.GetHBITMAP(Color(255,255,255), &result); return result;
		}
		void PF_SetTableEmpty(HWND empty, HWND table, bool isEmpty, const wchar_t* message)
		{
			if (!empty) return;
			if (isEmpty) { SetWindowTextW(empty, message); ShowWindow(empty, SW_SHOW); }
			else ShowWindow(empty, SW_HIDE);
		}
	}

	void Application::BuildAdminPortfolioPage(HWND parent)
	{
		PF_Label(window_, parent, 10301, L"Portfolio Management", 255, 25, 700, 38, titleFont_);
		PF_Label(window_, parent, 10302, L"Search students by Student ID or name", 260, 76, 275, 20, regularFont_);
		portfolioSearchEdit_ = PF_Edit(window_, parent, IDC_PORTFOLIO_SEARCH, 260, 100, 275, 32, regularFont_);
		portfolioStudentsTable_ = PF_Table(window_, parent, IDC_PORTFOLIO_STUDENTS, 260, 143, 275, 505,
			{ {L"Student ID", 95}, {L"Student Name", 175} }, regularFont_);

		auto& v = adminPortfolioView_;
		v.profilePicture = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_BITMAP | SS_CENTERIMAGE,
			555, 72, 105, 112, window_, reinterpret_cast<HMENU>(10303), instance_, nullptr); PF_SetPage(v.profilePicture, parent);
		v.fullName = PF_Label(window_, parent, 10304, L"Select a student", 675, 72, 490, 30, headerFont_);
		v.studentId = PF_Label(window_, parent, 10305, L"Student ID: —", 675, 105, 490, 20, regularFont_);
		v.program = PF_Label(window_, parent, 10306, L"Course / Program: —", 675, 127, 300, 20, regularFont_);
		v.yearLevel = PF_Label(window_, parent, 10307, L"Year Level: —", 675, 149, 220, 20, regularFont_);
		v.section = PF_Label(window_, parent, 10308, L"Section: —", 900, 149, 200, 20, regularFont_);
		v.academicStatus = PF_Label(window_, parent, 10309, L"Academic Status: —", 675, 171, 350, 20, regularFont_);
		v.email = PF_Label(window_, parent, 10332, L"Email: —", 900, 127, 280, 20, regularFont_);
		v.contactNumber = PF_Label(window_, parent, 10333, L"Contact: —", 900, 149, 260, 20, regularFont_);
		PF_Label(window_, parent, 10310, L"Academic Performance", 555, 203, 250, 23, headerFont_);
		PF_Label(window_, parent, 10311, L"Cumulative GWA", 555, 232, 130, 18, regularFont_);
		v.gwa = PF_Label(window_, parent, 10312, L"—", 555, 251, 130, 28, headerFont_);
		PF_Label(window_, parent, 10313, L"Units Earned", 700, 232, 130, 18, regularFont_);
		v.units = PF_Label(window_, parent, 10314, L"0.0", 700, 251, 130, 28, headerFont_);
		PF_Label(window_, parent, 10315, L"Subject Records", 845, 232, 150, 18, regularFont_);
		v.gradeCount = PF_Label(window_, parent, 10316, L"0", 845, 251, 100, 28, headerFont_);
		PF_Label(window_, parent, 10317, L"Attendance", 555, 286, 200, 23, headerFont_);
		PF_Label(window_, parent, 10318, L"Present", 555, 313, 88, 18, regularFont_); v.attendancePresent = PF_Label(window_, parent, 10319, L"0", 555, 332, 80, 25, headerFont_);
		PF_Label(window_, parent, 10320, L"Late", 665, 313, 70, 18, regularFont_); v.attendanceLate = PF_Label(window_, parent, 10321, L"0", 665, 332, 70, 25, headerFont_);
		PF_Label(window_, parent, 10322, L"Absent", 755, 313, 80, 18, regularFont_); v.attendanceAbsent = PF_Label(window_, parent, 10323, L"0", 755, 332, 80, 25, headerFont_);
		PF_Label(window_, parent, 10324, L"Excused", 850, 313, 80, 18, regularFont_); v.attendanceExcused = PF_Label(window_, parent, 10325, L"0", 850, 332, 80, 25, headerFont_);
		PF_Label(window_, parent, 10326, L"Rate", 945, 313, 75, 18, regularFont_); v.attendancePercent = PF_Label(window_, parent, 10327, L"0.00%", 945, 332, 90, 25, headerFont_);
		PF_Label(window_, parent, 10328, L"Academic History / Subject Grades", 555, 365, 390, 22, headerFont_);
		v.gradesTable = PF_Table(window_, parent, IDC_PORTFOLIO_ADMIN_GRADES, 555, 391, 625, 115,
			{ {L"Code", 75}, {L"Subject", 155}, {L"Units", 55}, {L"Grade", 60}, {L"Semester", 105}, {L"Academic Year", 105} }, regularFont_);
		v.gradesEmpty = PF_Label(window_, parent, 10329, L"No subject grade records.", 565, 430, 600, 22, regularFont_);
		PF_Label(window_, parent, 10330, L"Academic Achievements", 555, 515, 300, 22, headerFont_);
		PF_Button(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_ADD, L"Add", 842, 510, 75, 30, regularFont_);
		PF_Button(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_EDIT, L"Edit", 922, 510, 75, 30, regularFont_);
		PF_Button(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_DELETE, L"Delete", 1002, 510, 85, 30, regularFont_);
		v.achievementsTable = PF_Table(window_, parent, IDC_PORTFOLIO_ADMIN_ACHIEVEMENTS, 555, 544, 625, 124,
			{ {L"Title", 115}, {L"Description", 150}, {L"Year", 80}, {L"Semester", 90}, {L"Date Awarded", 95}, {L"Recognition", 145} }, regularFont_);
		v.achievementsEmpty = PF_Label(window_, parent, 10331, L"No achievements have been recorded.", 565, 590, 600, 22, regularFont_);
	}

	void Application::BuildStudentPortfolioPage(HWND parent)
	{
		PF_Label(window_, parent, 10401, L"My Portfolio", 255, 25, 700, 38, titleFont_);
		PF_Label(window_, parent, 10402, L"A summary of your profile, academic history, and recorded achievements.", 260, 68, 800, 22, regularFont_);
		auto& v = studentPortfolioView_;
		v.profilePicture = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_BITMAP | SS_CENTERIMAGE,
			270, 100, 115, 120, window_, reinterpret_cast<HMENU>(10403), instance_, nullptr); PF_SetPage(v.profilePicture, parent);
		v.fullName = PF_Label(window_, parent, 10404, L"", 410, 100, 690, 32, headerFont_);
		v.studentId = PF_Label(window_, parent, 10405, L"Student ID: —", 410, 137, 300, 20, regularFont_);
		v.program = PF_Label(window_, parent, 10406, L"Course / Program: —", 410, 160, 360, 20, regularFont_);
		v.yearLevel = PF_Label(window_, parent, 10407, L"Year Level: —", 410, 184, 210, 20, regularFont_);
		v.section = PF_Label(window_, parent, 10408, L"Section: —", 635, 184, 200, 20, regularFont_);
		v.academicStatus = PF_Label(window_, parent, 10409, L"Academic Status: —", 410, 207, 340, 20, regularFont_);
		v.email = PF_Label(window_, parent, 10433, L"Email: —", 790, 137, 360, 20, regularFont_);
		v.contactNumber = PF_Label(window_, parent, 10434, L"Contact: —", 790, 160, 320, 20, regularFont_);

		PF_Label(window_, parent, 10410, L"Academic Performance", 270, 245, 260, 24, headerFont_);
		PF_Label(window_, parent, 10411, L"Cumulative GWA", 270, 277, 150, 18, regularFont_); v.gwa = PF_Label(window_, parent, 10412, L"—", 270, 298, 150, 28, headerFont_);
		PF_Label(window_, parent, 10413, L"Units Earned", 465, 277, 150, 18, regularFont_); v.units = PF_Label(window_, parent, 10414, L"0.0", 465, 298, 150, 28, headerFont_);
		PF_Label(window_, parent, 10415, L"Subject Records", 660, 277, 150, 18, regularFont_); v.gradeCount = PF_Label(window_, parent, 10416, L"0", 660, 298, 100, 28, headerFont_);
		PF_Label(window_, parent, 10417, L"Attendance Summary", 270, 337, 280, 24, headerFont_);
		PF_Label(window_, parent, 10418, L"Present", 270, 367, 100, 18, regularFont_); v.attendancePresent = PF_Label(window_, parent, 10419, L"0", 270, 387, 80, 25, headerFont_);
		PF_Label(window_, parent, 10420, L"Late", 425, 367, 80, 18, regularFont_); v.attendanceLate = PF_Label(window_, parent, 10421, L"0", 425, 387, 70, 25, headerFont_);
		PF_Label(window_, parent, 10422, L"Absent", 560, 367, 80, 18, regularFont_); v.attendanceAbsent = PF_Label(window_, parent, 10423, L"0", 560, 387, 70, 25, headerFont_);
		PF_Label(window_, parent, 10424, L"Excused", 695, 367, 80, 18, regularFont_); v.attendanceExcused = PF_Label(window_, parent, 10425, L"0", 695, 387, 70, 25, headerFont_);
		PF_Label(window_, parent, 10426, L"Rate", 830, 367, 80, 18, regularFont_); v.attendancePercent = PF_Label(window_, parent, 10427, L"0.00%", 830, 387, 90, 25, headerFont_);
		PF_Label(window_, parent, 10428, L"Academic History / Subject Grades", 270, 430, 400, 22, headerFont_);
		v.gradesTable = PF_Table(window_, parent, IDC_PORTFOLIO_STUDENT_GRADES, 270, 456, 900, 100,
			{ {L"Code", 100}, {L"Subject", 245}, {L"Units", 70}, {L"Grade", 70}, {L"Semester", 145}, {L"Academic Year", 135} }, regularFont_);
		v.gradesEmpty = PF_Label(window_, parent, 10429, L"No subject grade records.", 280, 493, 870, 22, regularFont_);
		PF_Label(window_, parent, 10430, L"Academic Achievements", 270, 567, 350, 22, headerFont_);
		v.achievementsTable = PF_Table(window_, parent, IDC_PORTFOLIO_STUDENT_ACHIEVEMENTS, 270, 592, 900, 94,
			{ {L"Title", 140}, {L"Description", 220}, {L"Academic Year", 120}, {L"Semester", 135}, {L"Date Awarded", 120}, {L"Recognition", 160} }, regularFont_);
		v.achievementsEmpty = PF_Label(window_, parent, 10431, L"No achievements have been recorded.", 280, 625, 870, 22, regularFont_);
		PF_Label(window_, parent, 10432, L"Certificates and supporting document storage are not enabled in this project.", 270, 691, 780, 18, regularFont_);
	}

	void Application::BuildAchievementFormPage(HWND parent)
	{
		PF_Label(window_, parent, 10501, L"Achievement Record", 260, 30, 600, 38, titleFont_);
		PF_Label(window_, parent, 10502, L"Title *", 280, 100, 300, 20, regularFont_);
		PF_Edit(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_TITLE, 280, 123, 620, 32, regularFont_);
		PF_Label(window_, parent, 10503, L"Description *", 280, 169, 300, 20, regularFont_);
		PF_Edit(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_DESCRIPTION, 280, 192, 620, 72, regularFont_, true);
		PF_Label(window_, parent, 10504, L"Academic Year (e.g. 2025-2026)", 280, 278, 270, 20, regularFont_);
		PF_Edit(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_YEAR, 280, 301, 280, 32, regularFont_);
		PF_Label(window_, parent, 10505, L"Semester", 580, 278, 240, 20, regularFont_);
		PF_Edit(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_SEMESTER, 580, 301, 320, 32, regularFont_);
		PF_Label(window_, parent, 10506, L"Date Awarded * (YYYY-MM-DD)", 280, 348, 270, 20, regularFont_);
		PF_Edit(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_DATE, 280, 371, 280, 32, regularFont_);
		PF_Label(window_, parent, 10507, L"Related Recognition / Accomplishment", 280, 418, 340, 20, regularFont_);
		PF_Edit(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_RECOGNITION, 280, 441, 620, 32, regularFont_);
		PF_Label(window_, parent, 10508, L"Achievements are entered by an administrator. No awards are created automatically.", 280, 492, 700, 23, regularFont_);
		PF_Button(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_SAVE, L"Save Achievement", 280, 545, 180, 38, mediumFont_);
		PF_Button(window_, parent, IDC_PORTFOLIO_ACHIEVEMENT_CANCEL, L"Cancel", 472, 545, 120, 38, regularFont_);
	}

	void Application::ShowAdminPortfolioPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{ MessageBoxW(window_, L"Access denied. Administrator privileges are required for Portfolio Management.", L"Access Control", MB_ICONWARNING); return; }
		ShowPage(pageAdminPortfolio_); portfolioSelectedStudentId_.clear(); SetWindowTextW(portfolioSearchEdit_, L"");
		RecordActivity(currentAccount_, L"Portfolio management opened", L"Portfolio");
		RefreshPortfolioStudentTable(); RefreshPortfolioView(adminPortfolioView_, L"");
	}

	void Application::ShowStudentPortfolioPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Student) { ShowLoginPage(); return; }
		ShowPage(pageStudentPortfolio_);
		RecordActivity(currentAccount_, L"Portfolio viewed", L"Portfolio");
		// Ownership is sourced only from the authenticated account, never from a control or caller.
		RefreshPortfolioView(studentPortfolioView_, currentAccount_.linkedStudentId);
	}

	void Application::RefreshPortfolioStudentTable()
	{
		if (!portfolioStudentsTable_ || !hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		ListView_DeleteAllItems(portfolioStudentsTable_);
		std::wstring search = PF_Text(window_, IDC_PORTFOLIO_SEARCH);
		auto students = db_.Search(search, L"", L"", L"");
		if (students.empty() && search.empty()) students = store_.Students();
		bool selectedStudentVisible = false;
		for (int row = 0; row < static_cast<int>(students.size()); ++row)
		{
			const auto& student = students[row]; LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = row; item.pszText = const_cast<LPWSTR>(student.studentId.c_str());
			ListView_InsertItem(portfolioStudentsTable_, &item);
			ListView_SetItemText(portfolioStudentsTable_, row, 1, const_cast<LPWSTR>(student.fullName.c_str()));
			if (!portfolioSelectedStudentId_.empty() && student.studentId == portfolioSelectedStudentId_)
			{
				selectedStudentVisible = true;
				ListView_SetItemState(portfolioStudentsTable_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
			}
		}
		if (!portfolioSelectedStudentId_.empty() && selectedStudentVisible) RefreshSelectedAdminPortfolio();
		else if (!selectedStudentVisible) { portfolioSelectedStudentId_.clear(); RefreshPortfolioView(adminPortfolioView_, L""); }
	}

	void Application::RefreshSelectedAdminPortfolio()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		int row = ListView_GetNextItem(portfolioStudentsTable_, -1, LVNI_SELECTED);
		if (row >= 0)
		{
			wchar_t id[256]{}; ListView_GetItemText(portfolioStudentsTable_, row, 0, id, 256); portfolioSelectedStudentId_ = id;
			RefreshPortfolioView(adminPortfolioView_, portfolioSelectedStudentId_);
		}
	}

	void Application::RefreshPortfolioView(PortfolioViewControls& v, const std::wstring& studentId)
	{
		bool studentPage = (&v == &studentPortfolioView_);
		if (studentPage && (!hasCurrentAccount_ || currentAccount_.role != Role::Student || studentId != currentAccount_.linkedStudentId)) return;
		const StudentRecord* student = studentId.empty() ? nullptr : db_.FindById(studentId);
		if (!student && !studentId.empty()) student = store_.FindStudent(studentId);
		if (!student)
		{
			SetWindowTextW(v.fullName, studentPage ? L"Your account is not linked to a student record." : L"Select a student");
			SetWindowTextW(v.studentId, L"Student ID: —"); SetWindowTextW(v.program, L"Course / Program: —");
			SetWindowTextW(v.yearLevel, L"Year Level: —"); SetWindowTextW(v.section, L"Section: —"); SetWindowTextW(v.academicStatus, L"Academic Status: —");
			SetWindowTextW(v.email, L"Email: —"); SetWindowTextW(v.contactNumber, L"Contact: —");
			SetWindowTextW(v.gwa, L"—"); SetWindowTextW(v.units, L"0.0"); SetWindowTextW(v.gradeCount, L"0");
			for (HWND table : { v.gradesTable, v.achievementsTable }) if (table) ListView_DeleteAllItems(table);
			PF_SetTableEmpty(v.gradesEmpty, v.gradesTable, true, L"No student selected.");
			PF_SetTableEmpty(v.achievementsEmpty, v.achievementsTable, true, L"No student selected.");
			for (HWND label : {v.attendancePresent, v.attendanceLate, v.attendanceAbsent, v.attendanceExcused}) SetWindowTextW(label, L"0");
			SetWindowTextW(v.attendancePercent, L"0.00%");
			if (v.profileBitmap) { DeleteObject(v.profileBitmap); v.profileBitmap = nullptr; }
			SendMessageW(v.profilePicture, STM_SETIMAGE, IMAGE_BITMAP, 0); return;
		}

		SetWindowTextW(v.fullName, student->fullName.c_str());
		SetWindowTextW(v.studentId, (L"Student ID: " + student->studentId).c_str());
		SetWindowTextW(v.program, (L"Course / Program: " + student->program).c_str());
		SetWindowTextW(v.yearLevel, (L"Year Level: " + student->yearLevel).c_str());
		SetWindowTextW(v.section, (L"Section: " + student->section).c_str());
		SetWindowTextW(v.academicStatus, (L"Academic Status: " + student->academicStatus).c_str());
		SetWindowTextW(v.email, (L"Email: " + student->email).c_str());
		SetWindowTextW(v.contactNumber, (L"Contact: " + student->contactNumber).c_str());
		if (v.profileBitmap) DeleteObject(v.profileBitmap);
		RECT photoRect{}; GetClientRect(v.profilePicture, &photoRect);
		v.profileBitmap = PF_ProfileBitmap(*student, (std::max)(1L, photoRect.right), (std::max)(1L, photoRect.bottom));
		SendMessageW(v.profilePicture, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(v.profileBitmap));

		auto grades = db_.GetGrades(studentId); double units = 0.0; double gwa = db_.ComputeGWA(grades, units);
		SetWindowTextW(v.gwa, units > 0.0 ? PF_FormatDouble(gwa).c_str() : L"No grades yet");
		SetWindowTextW(v.units, PF_FormatDouble(units, 1).c_str()); SetWindowTextW(v.gradeCount, std::to_wstring(grades.size()).c_str());
		if (v.gradesTable) ListView_DeleteAllItems(v.gradesTable);
		for (int row = 0; row < static_cast<int>(grades.size()); ++row)
		{
			const auto& g = grades[row]; LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = row; item.pszText = const_cast<LPWSTR>(g.subjectCode.c_str()); ListView_InsertItem(v.gradesTable, &item);
			ListView_SetItemText(v.gradesTable, row, 1, const_cast<LPWSTR>(g.subjectName.c_str()));
			std::wstring unitText = PF_FormatDouble(g.units, 1), gradeText = PF_FormatDouble(g.grade);
			ListView_SetItemText(v.gradesTable, row, 2, unitText.data()); ListView_SetItemText(v.gradesTable, row, 3, gradeText.data());
			ListView_SetItemText(v.gradesTable, row, 4, const_cast<LPWSTR>(g.semester.c_str())); ListView_SetItemText(v.gradesTable, row, 5, const_cast<LPWSTR>(g.academicYear.c_str()));
		}
		PF_SetTableEmpty(v.gradesEmpty, v.gradesTable, grades.empty(), L"No subject grade records.");

		AttendanceSummary attendance = db_.GetAttendanceSummary(studentId);
		SetWindowTextW(v.attendancePresent, std::to_wstring(attendance.presentDays).c_str());
		SetWindowTextW(v.attendanceLate, std::to_wstring(attendance.lateDays).c_str());
		SetWindowTextW(v.attendanceAbsent, std::to_wstring(attendance.absentDays).c_str());
		SetWindowTextW(v.attendanceExcused, std::to_wstring(attendance.excusedDays).c_str());
		SetWindowTextW(v.attendancePercent, (PF_FormatDouble(attendance.attendancePct) + L"%").c_str());

		auto achievements = db_.GetAchievements(studentId);
		if (v.achievementsTable) ListView_DeleteAllItems(v.achievementsTable);
		for (int row = 0; row < static_cast<int>(achievements.size()); ++row)
		{
			const auto& a = achievements[row]; LVITEMW item{}; item.mask = LVIF_TEXT | LVIF_PARAM; item.iItem = row; item.lParam = static_cast<LPARAM>(a.achievementId); item.pszText = const_cast<LPWSTR>(a.title.c_str()); ListView_InsertItem(v.achievementsTable, &item);
			std::wstring context = a.academicYear;
			ListView_SetItemText(v.achievementsTable, row, 1, const_cast<LPWSTR>(a.description.c_str()));
			ListView_SetItemText(v.achievementsTable, row, 2, const_cast<LPWSTR>(context.c_str()));
			ListView_SetItemText(v.achievementsTable, row, 3, const_cast<LPWSTR>(a.semester.c_str()));
			ListView_SetItemText(v.achievementsTable, row, 4, const_cast<LPWSTR>(a.dateAwarded.c_str()));
			ListView_SetItemText(v.achievementsTable, row, 5, const_cast<LPWSTR>(a.recognition.c_str()));
		}
		PF_SetTableEmpty(v.achievementsEmpty, v.achievementsTable, achievements.empty(), L"No achievements have been recorded.");
	}

	void Application::ShowAchievementForm(const AchievementRecord* record)
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || portfolioSelectedStudentId_.empty()) return;
		const StudentRecord* student = db_.FindById(portfolioSelectedStudentId_); if (!student) return;
		editingAchievementId_ = record ? record->achievementId : 0;
		ShowPage(pageAchievementForm_);
		SetWindowTextW(GetDlgItem(window_, 10501), record ? L"Edit Achievement" : L"Add Achievement");
		SetWindowTextW(GetDlgItem(window_, IDC_PORTFOLIO_ACHIEVEMENT_TITLE), record ? record->title.c_str() : L"");
		SetWindowTextW(GetDlgItem(window_, IDC_PORTFOLIO_ACHIEVEMENT_DESCRIPTION), record ? record->description.c_str() : L"");
		SetWindowTextW(GetDlgItem(window_, IDC_PORTFOLIO_ACHIEVEMENT_YEAR), record ? record->academicYear.c_str() : L"");
		SetWindowTextW(GetDlgItem(window_, IDC_PORTFOLIO_ACHIEVEMENT_SEMESTER), record ? record->semester.c_str() : L"");
		SetWindowTextW(GetDlgItem(window_, IDC_PORTFOLIO_ACHIEVEMENT_DATE), record ? record->dateAwarded.c_str() : L"");
		SetWindowTextW(GetDlgItem(window_, IDC_PORTFOLIO_ACHIEVEMENT_RECOGNITION), record ? record->recognition.c_str() : L"");
	}

	void Application::SaveAchievementForm()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || portfolioSelectedStudentId_.empty()) return;
		AchievementRecord record; record.achievementId = editingAchievementId_; record.studentId = portfolioSelectedStudentId_;
		record.title = PF_Text(window_, IDC_PORTFOLIO_ACHIEVEMENT_TITLE);
		record.description = PF_Text(window_, IDC_PORTFOLIO_ACHIEVEMENT_DESCRIPTION);
		record.academicYear = PF_Text(window_, IDC_PORTFOLIO_ACHIEVEMENT_YEAR);
		record.semester = PF_Text(window_, IDC_PORTFOLIO_ACHIEVEMENT_SEMESTER);
		record.dateAwarded = PF_Text(window_, IDC_PORTFOLIO_ACHIEVEMENT_DATE);
		record.recognition = PF_Text(window_, IDC_PORTFOLIO_ACHIEVEMENT_RECOGNITION);
		std::wstring error;
		bool ok = editingAchievementId_ > 0 ? db_.UpdateAchievement(record, error) : db_.AddAchievement(record, error);
		if (!ok) { MessageBoxW(window_, error.c_str(), L"Achievement", MB_ICONWARNING); return; }
		RecordActivity(currentAccount_, editingAchievementId_ > 0 ? L"Achievement updated" : L"Achievement added", L"Portfolio",
			L"Student ID: " + record.studentId + L"; title: " + record.title + L"; academic year: " + record.academicYear);
		ShowPage(pageAdminPortfolio_); RefreshPortfolioView(adminPortfolioView_, portfolioSelectedStudentId_);
	}

	void Application::DeleteSelectedAchievement()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || portfolioSelectedStudentId_.empty()) return;
		int row = ListView_GetNextItem(adminPortfolioView_.achievementsTable, -1, LVNI_SELECTED);
		if (row < 0) { MessageBoxW(window_, L"Select an achievement to delete.", L"Achievement", MB_ICONINFORMATION); return; }
		LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = row;
		if (!ListView_GetItem(adminPortfolioView_.achievementsTable, &item)) return;
		if (MessageBoxW(window_, L"Delete the selected achievement record?", L"Confirm deletion", MB_YESNO | MB_ICONWARNING) != IDYES) return;
		std::wstring error;
		if (!db_.DeleteAchievement(static_cast<int64_t>(item.lParam), error)) { MessageBoxW(window_, error.c_str(), L"Achievement", MB_ICONERROR); return; }
		RecordActivity(currentAccount_, L"Achievement deleted", L"Portfolio", L"Student ID: " + portfolioSelectedStudentId_ + L"; achievement ID: " + std::to_wstring(static_cast<int64_t>(item.lParam)));
		RefreshPortfolioView(adminPortfolioView_, portfolioSelectedStudentId_);
	}
}
