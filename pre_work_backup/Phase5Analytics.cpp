#include "Phase1App.h"

#include <commctrl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cwctype>
#include <iomanip>
#include <sstream>

using namespace Gdiplus;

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
	}

	// -------------------------------------------------------------------------
	// Build Academic Analytics Page
	// -------------------------------------------------------------------------
	void Application::BuildAcademicAnalyticsPage(HWND parent)
	{
		PhaseLabel(window_, parent, 3501, L"Academic Performance Analytics", 260, 30, 520, 38, titleFont_);
		PhaseLabel(window_, parent, 3502, L"Institutional performance metrics, GWA distribution brackets, course evaluations, and student breakdowns.", 260, 72, 700, 24, regularFont_);

		// Toolbar: Filters
		analyticsYearCombo_ = PhaseCombo(window_, parent, IDC_ANALYTICS_YEAR_FILTER, 260, 108, 120, regularFont_,
			{ L"All Years", L"2026-2027", L"2025-2026", L"2024-2025", L"2023-2024" });

		analyticsSemCombo_ = PhaseCombo(window_, parent, IDC_ANALYTICS_SEM_FILTER, 388, 108, 130, regularFont_,
			{ L"All Semesters", L"1st Semester", L"2nd Semester", L"Summer" });

		analyticsCourseCombo_ = PhaseCombo(window_, parent, IDC_ANALYTICS_COURSE_FILTER, 525, 108, 130, regularFont_,
			{ L"All Courses", L"BSIS", L"BSIT", L"BSCS", L"BA", L"HRM", L"ENGINEERING", L"EDUC", L"CRIMINOLOGY", L"NURSING", L"FA" });

		analyticsLevelCombo_ = PhaseCombo(window_, parent, IDC_ANALYTICS_LEVEL_FILTER, 662, 108, 115, regularFont_,
			{ L"All Years", L"1st Year", L"2nd Year", L"3rd Year", L"4th Year" });

		PhaseButton(window_, parent, IDC_ANALYTICS_RESET_FILTERS, L"Reset Filters", 784, 108, 95, 30, regularFont_);

		// Student Selector & View Button
		analyticsStudentCombo_ = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 888, 108, 185, 240, window_, reinterpret_cast<HMENU>(IDC_ANALYTICS_STUDENT_COMBO), GetModuleHandleW(nullptr), nullptr);
		AssignPage(analyticsStudentCombo_, parent);
		SendMessageW(analyticsStudentCombo_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);

		PhaseButton(window_, parent, IDC_ANALYTICS_VIEW_STUDENT_BTN, L"View Student", 1080, 108, 100, 30, mediumFont_);

		// 4 Summary Metric Cards (y=150, h=68)
		// Card 1: Graded Students
		PhaseLabel(window_, parent, 3503, L"Graded Students", 275, 155, 190, 18, regularFont_);
		analyticsStatGradedLabel_ = PhaseLabel(window_, parent, IDC_ANALYTICS_STAT_GRADED_COUNT, L"0", 275, 175, 190, 36, headerFont_);

		// Card 2: Overall Average GWA
		PhaseLabel(window_, parent, 3504, L"Overall Average GWA", 505, 155, 190, 18, regularFont_);
		analyticsStatAvgGwaLabel_ = PhaseLabel(window_, parent, IDC_ANALYTICS_STAT_AVG_GWA, L"0.00", 505, 175, 190, 36, headerFont_);

		// Card 3: Complete Records
		PhaseLabel(window_, parent, 3505, L"Complete Records", 735, 155, 190, 18, regularFont_);
		analyticsStatCompleteLabel_ = PhaseLabel(window_, parent, IDC_ANALYTICS_STAT_COMPLETE_COUNT, L"0", 735, 175, 190, 36, headerFont_);

		// Card 4: Incomplete / Pending
		PhaseLabel(window_, parent, 3506, L"Incomplete / Pending", 965, 155, 200, 18, regularFont_);
		analyticsStatIncompleteLabel_ = PhaseLabel(window_, parent, IDC_ANALYTICS_STAT_INCOMPLETE_COUNT, L"0", 965, 175, 200, 36, headerFont_);

		// Card D: Subject Performance Table (Bottom Right, x=730, y=470, w=450, h=215)
		PhaseLabel(window_, parent, 3507, L"Subject Performance Analysis", 745, 480, 420, 22, headerFont_);

		analyticsSubjectList_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
			WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
			745, 508, 420, 168, window_, reinterpret_cast<HMENU>(IDC_ANALYTICS_SUBJECT_LIST), GetModuleHandleW(nullptr), nullptr);
		AssignPage(analyticsSubjectList_, parent);
		SendMessageW(analyticsSubjectList_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		ListView_SetExtendedListViewStyle(analyticsSubjectList_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

		const wchar_t* subCols[] = { L"Subject", L"Avg Grade", L"Records", L"Remarks" };
		const int subWidths[] = { 150, 80, 80, 90 };
		for (int i = 0; i < 4; ++i)
		{
			LVCOLUMNW col{};
			col.mask = LVCF_TEXT | LVCF_WIDTH;
			col.cx = subWidths[i];
			col.pszText = const_cast<LPWSTR>(subCols[i]);
			ListView_InsertColumn(analyticsSubjectList_, i, &col);
		}

		// Empty state label
		analyticsEmptyLabel_ = CreateWindowExW(0, L"STATIC", L"No academic records found for the selected filter criteria.",
			WS_CHILD | SS_CENTER, 350, 420, 720, 30, window_, reinterpret_cast<HMENU>(IDC_ANALYTICS_EMPTY_LABEL), GetModuleHandleW(nullptr), nullptr);
		AssignPage(analyticsEmptyLabel_, parent);
		SendMessageW(analyticsEmptyLabel_, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);
	}

	// -------------------------------------------------------------------------
	// Navigation & Refresh
	// -------------------------------------------------------------------------
	void Application::ShowAcademicAnalyticsPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_, L"Access denied. Administrator privileges are required to view Academic Performance Analytics.", L"Access Control", MB_ICONWARNING);
			return;
		}

		ShowPage(pageAnalytics_);

		// Populate student dropdown
		if (analyticsStudentCombo_)
		{
			SendMessageW(analyticsStudentCombo_, CB_RESETCONTENT, 0, 0);
			auto students = db_.LoadAll();
			if (students.empty()) students = store_.Students();

			for (const auto& s : students)
			{
				std::wstring item = s.studentId + L" - " + s.fullName;
				SendMessageW(analyticsStudentCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
			}
			SendMessageW(analyticsStudentCombo_, CB_SETCURSEL, 0, 0);
		}

		RefreshAnalyticsDashboard();
	}

	void Application::RefreshAnalyticsDashboard()
	{
		std::wstring yr = SelectedComboText(window_, IDC_ANALYTICS_YEAR_FILTER);
		std::wstring sem = SelectedComboText(window_, IDC_ANALYTICS_SEM_FILTER);
		std::wstring course = SelectedComboText(window_, IDC_ANALYTICS_COURSE_FILTER);
		std::wstring yrLvl = SelectedComboText(window_, IDC_ANALYTICS_LEVEL_FILTER);

		// 1. Summary metrics
		auto summary = db_.GetAnalyticsSummary(yr, sem, course, yrLvl);

		wchar_t buf[64]{};
		swprintf_s(buf, L"%d", summary.totalStudentsWithGrades);
		SetWindowTextW(analyticsStatGradedLabel_, buf);

		swprintf_s(buf, (summary.overallAverageGwa > 0.0) ? L"%.2f" : L"0.00", summary.overallAverageGwa);
		SetWindowTextW(analyticsStatAvgGwaLabel_, buf);

		swprintf_s(buf, L"%d", summary.totalStudentsComplete);
		SetWindowTextW(analyticsStatCompleteLabel_, buf);

		swprintf_s(buf, L"%d", summary.totalStudentsIncomplete);
		SetWindowTextW(analyticsStatIncompleteLabel_, buf);

		// 2. Populate Subject Performance Table
		if (analyticsSubjectList_)
		{
			ListView_DeleteAllItems(analyticsSubjectList_);
			auto subjects = db_.GetSubjectPerformance(yr, sem, course, yrLvl);

			for (size_t i = 0; i < subjects.size(); ++i)
			{
				const auto& sp = subjects[i];
				LVITEMW item{};
				item.mask = LVIF_TEXT;
				item.iItem = static_cast<int>(i);
				item.iSubItem = 0;
				item.pszText = const_cast<LPWSTR>(sp.category.c_str());
				ListView_InsertItem(analyticsSubjectList_, &item);

				wchar_t gBuf[32]{};
				swprintf_s(gBuf, L"%.2f", sp.averageGwa);
				ListView_SetItemText(analyticsSubjectList_, static_cast<int>(i), 1, gBuf);

				wchar_t cBuf[32]{};
				swprintf_s(cBuf, L"%d", sp.count);
				ListView_SetItemText(analyticsSubjectList_, static_cast<int>(i), 2, cBuf);

				const wchar_t* rem = (sp.averageGwa <= 3.00) ? L"Passed" : L"Failed";
				ListView_SetItemText(analyticsSubjectList_, static_cast<int>(i), 3, const_cast<LPWSTR>(rem));
			}
		}

		// 3. Empty state handling
		if (analyticsEmptyLabel_)
		{
			ShowWindow(analyticsEmptyLabel_, (summary.totalStudentsWithGrades == 0) ? SW_SHOW : SW_HIDE);
		}

		// Request repaint for custom chart areas
		InvalidateRect(window_, nullptr, FALSE);
	}

	// -------------------------------------------------------------------------
	// Individual Student Breakdown Dialog
	// -------------------------------------------------------------------------
	void Application::ShowStudentAnalyticsDetail(const std::wstring& studentId)
	{
		if (studentId.empty())
		{
			MessageBoxW(window_, L"Please select a student from the dropdown list to view details.", L"Student Details", MB_ICONINFORMATION);
			return;
		}

		const StudentRecord* st = db_.FindById(studentId);
		if (!st) st = store_.FindStudent(studentId);
		if (!st)
		{
			MessageBoxW(window_, L"The selected student record could not be found.", L"Student Details", MB_ICONWARNING);
			return;
		}

		auto history = db_.GetStudentTermHistory(studentId);
		auto allGrades = db_.GetGrades(studentId);
		double totalUnits = 0.0;
		double cumulativeGwa = db_.ComputeGWA(allGrades, totalUnits);

		std::wostringstream msg;
		msg << L"STUDENT ACADEMIC PERFORMANCE BREAKDOWN\n";
		msg << L"=========================================\n\n";
		msg << L"Student ID: " << st->studentId << L"\n";
		msg << L"Full Name: " << st->fullName << L"\n";
		msg << L"Program: " << st->program << L" (" << st->yearLevel << L")\n";
		msg << L"Section: " << st->section << L"  |  Status: " << st->academicStatus << L"\n\n";

		msg << L"CUMULATIVE PERFORMANCE:\n";
		msg << L"-----------------------------------------\n";
		wchar_t gwaBuf[64]{};
		swprintf_s(gwaBuf, L"Overall Cumulative GWA: %.2f\nTotal Earned Units: %.1f\nTotal Graded Subjects: %zu\n\n",
			cumulativeGwa, totalUnits, allGrades.size());
		msg << gwaBuf;

		msg << L"SEMESTER-BY-SEMESTER GWA HISTORY:\n";
		msg << L"-----------------------------------------\n";
		if (history.empty())
		{
			msg << L"No semester grade records available.\n";
		}
		else
		{
			for (const auto& term : history)
			{
				wchar_t tBuf[128]{};
				swprintf_s(tBuf, L"• %s (%s): GWA %.2f  [Units: %.1f, Subjects: %d]\n",
					term.semester.c_str(), term.academicYear.c_str(), term.termGwa, term.termUnits, term.subjectCount);
				msg << tBuf;
			}
		}

		msg << L"\nSUBJECT GRADES BREAKDOWN:\n";
		msg << L"-----------------------------------------\n";
		if (allGrades.empty())
		{
			msg << L"No individual subject grades recorded.\n";
		}
		else
		{
			for (const auto& g : allGrades)
			{
				wchar_t sBuf[256]{};
				swprintf_s(sBuf, L"• %s - %s: %.2f (%.1f units, %s)\n",
					g.subjectCode.c_str(), g.subjectName.c_str(), g.grade, g.units, (g.grade <= 3.00 ? L"Passed" : L"Failed"));
				msg << sBuf;
			}
		}

		MessageBoxW(window_, msg.str().c_str(), (L"Academic Profile: " + st->fullName).c_str(), MB_ICONINFORMATION);
	}

	// -------------------------------------------------------------------------
	// Draw Performance Charts with GDI+
	// -------------------------------------------------------------------------
	void Application::DrawAnalyticsCharts(HDC hdc)
	{
		if (activePage_ != pageAnalytics_) return;

		std::wstring yr = SelectedComboText(window_, IDC_ANALYTICS_YEAR_FILTER);
		std::wstring sem = SelectedComboText(window_, IDC_ANALYTICS_SEM_FILTER);
		std::wstring course = SelectedComboText(window_, IDC_ANALYTICS_COURSE_FILTER);
		std::wstring yrLvl = SelectedComboText(window_, IDC_ANALYTICS_LEVEL_FILTER);

		Graphics g(hdc);
		g.SetSmoothingMode(SmoothingModeAntiAlias);
		g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

		Gdiplus::Font fontTitle(L"Segoe UI", 11, FontStyleBold, UnitPixel);
		Gdiplus::Font fontRegular(L"Segoe UI", 10, FontStyleRegular, UnitPixel);
		Gdiplus::Font fontBold(L"Segoe UI", 10, FontStyleBold, UnitPixel);
		SolidBrush textBrush(Color(255, 30, 41, 59));
		SolidBrush mutedBrush(Color(255, 100, 116, 139));

		// ---------------------------------------------------------------------
		// Chart 1: GWA Distribution (Left Top Card: x=260, y=230, w=450, h=230)
		// ---------------------------------------------------------------------
		g.DrawString(L"GWA Distribution", -1, &fontTitle, PointF(275.0f, 240.0f), &textBrush);

		auto brackets = db_.GetGwaDistribution(yr, sem, course, yrLvl);
		Color bracketColors[] = {
			Color(255, 22, 163, 74),   // 1.00 - 1.49 (Green)
			Color(255, 37, 99, 235),   // 1.50 - 1.99 (Royal Blue)
			Color(255, 14, 165, 233),  // 2.00 - 2.49 (Light Blue)
			Color(255, 234, 179, 8),   // 2.50 - 2.99 (Amber)
			Color(255, 249, 115, 22),  // 3.00 (Orange)
			Color(255, 220, 38, 38)    // > 3.00 (Red)
		};

		float barStartX = 365.0f;
		float maxBarWidth = 240.0f;
		float startY = 265.0f;
		float barHeight = 16.0f;
		float spacing = 24.0f;

		for (size_t i = 0; i < brackets.size() && i < 6; ++i)
		{
			float y = startY + (i * spacing);
			// Label
			g.DrawString(brackets[i].label.c_str(), -1, &fontRegular, PointF(275.0f, y), &textBrush);

			// Bar background
			SolidBrush bgBrush(Color(255, 241, 245, 249));
			g.FillRectangle(&bgBrush, barStartX, y + 2.0f, maxBarWidth, barHeight);

			// Filled bar
			float barW = (maxBarWidth * static_cast<float>(brackets[i].percentage)) / 100.0f;
			if (brackets[i].count > 0 && barW < 4.0f) barW = 4.0f;

			SolidBrush fillBrush(bracketColors[i]);
			g.FillRectangle(&fillBrush, barStartX, y + 2.0f, barW, barHeight);

			// Count & %
			wchar_t cntBuf[32]{};
			swprintf_s(cntBuf, L"%d (%.0f%%)", brackets[i].count, brackets[i].percentage);
			g.DrawString(cntBuf, -1, &fontBold, PointF(barStartX + maxBarWidth + 8.0f, y), &textBrush);
		}

		// ---------------------------------------------------------------------
		// Chart 2: Course Performance (Right Top Card: x=730, y=230, w=450, h=230)
		// ---------------------------------------------------------------------
		g.DrawString(L"Course Performance (Average GWA)", -1, &fontTitle, PointF(745.0f, 240.0f), &textBrush);

		auto courses = db_.GetCoursePerformance(yr, sem, yrLvl);
		if (courses.empty())
		{
			g.DrawString(L"No course grade records available.", -1, &fontRegular, PointF(745.0f, 275.0f), &mutedBrush);
		}
		else
		{
			float cStartX = 845.0f;
			float cMaxW = 230.0f;
			float cStartY = 265.0f;
			float cSpacing = 24.0f;

			for (size_t i = 0; i < courses.size() && i < 6; ++i)
			{
				float y = cStartY + (i * cSpacing);
				g.DrawString(courses[i].category.c_str(), -1, &fontRegular, PointF(745.0f, y), &textBrush);

				// Bar bg
				SolidBrush bgBrush(Color(255, 241, 245, 249));
				g.FillRectangle(&bgBrush, cStartX, y + 2.0f, cMaxW, barHeight);

				// GWA is lower is better (1.0 to 5.0 scale). Normalizing width:
				// 1.0 -> 100% width, 5.0 -> 15% width
				double scorePct = (5.0 - courses[i].averageGwa) / 4.0;
				if (scorePct < 0.1) scorePct = 0.1;
				if (scorePct > 1.0) scorePct = 1.0;
				float barW = static_cast<float>(cMaxW * scorePct);

				Color courseColor = (courses[i].averageGwa <= 1.75) ? Color(255, 22, 163, 74) :
					(courses[i].averageGwa <= 2.25) ? Color(255, 37, 99, 235) :
					(courses[i].averageGwa <= 3.00) ? Color(255, 234, 179, 8) : Color(255, 220, 38, 38);

				SolidBrush fillBrush(courseColor);
				g.FillRectangle(&fillBrush, cStartX, y + 2.0f, barW, barHeight);

				wchar_t gBuf[32]{};
				swprintf_s(gBuf, L"%.2f", courses[i].averageGwa);
				g.DrawString(gBuf, -1, &fontBold, PointF(cStartX + cMaxW + 8.0f, y), &textBrush);
			}
		}

		// ---------------------------------------------------------------------
		// Chart 3: Semester & Year Comparison (Left Bottom Card: x=260, y=470, w=450, h=215)
		// ---------------------------------------------------------------------
		g.DrawString(L"Semester & Year Level Comparison", -1, &fontTitle, PointF(275.0f, 480.0f), &textBrush);

		auto sems = db_.GetSemesterPerformance(yr, course, yrLvl);
		auto yrLvls = db_.GetYearLevelPerformance(yr, sem, course);

		float yPos = 508.0f;
		g.DrawString(L"By Semester:", -1, &fontBold, PointF(275.0f, yPos), &textBrush);
		yPos += 20.0f;

		if (sems.empty())
		{
			g.DrawString(L"No semester comparison data available.", -1, &fontRegular, PointF(275.0f, yPos), &mutedBrush);
			yPos += 22.0f;
		}
		else
		{
			for (const auto& sm : sems)
			{
				g.DrawString(sm.category.c_str(), -1, &fontRegular, PointF(275.0f, yPos), &textBrush);

				SolidBrush bgBrush(Color(255, 241, 245, 249));
				g.FillRectangle(&bgBrush, 375.0f, yPos + 2.0f, 220.0f, 14.0f);

				double scorePct = (5.0 - sm.averageGwa) / 4.0;
				if (scorePct < 0.1) scorePct = 0.1;
				if (scorePct > 1.0) scorePct = 1.0;
				float barW = static_cast<float>(220.0f * scorePct);

				SolidBrush fillBrush(Color(255, 37, 99, 235));
				g.FillRectangle(&fillBrush, 375.0f, yPos + 2.0f, barW, 14.0f);

				wchar_t sBuf[32]{};
				swprintf_s(sBuf, L"%.2f", sm.averageGwa);
				g.DrawString(sBuf, -1, &fontBold, PointF(605.0f, yPos), &textBrush);

				yPos += 20.0f;
			}
		}

		yPos += 8.0f;
		g.DrawString(L"By Year Level:", -1, &fontBold, PointF(275.0f, yPos), &textBrush);
		yPos += 20.0f;

		if (yrLvls.empty())
		{
			g.DrawString(L"No year level data available.", -1, &fontRegular, PointF(275.0f, yPos), &mutedBrush);
		}
		else
		{
			for (const auto& yl : yrLvls)
			{
				g.DrawString(yl.category.c_str(), -1, &fontRegular, PointF(275.0f, yPos), &textBrush);

				SolidBrush bgBrush(Color(255, 241, 245, 249));
				g.FillRectangle(&bgBrush, 375.0f, yPos + 2.0f, 220.0f, 14.0f);

				double scorePct = (5.0 - yl.averageGwa) / 4.0;
				if (scorePct < 0.1) scorePct = 0.1;
				if (scorePct > 1.0) scorePct = 1.0;
				float barW = static_cast<float>(220.0f * scorePct);

				SolidBrush fillBrush(Color(255, 14, 165, 233));
				g.FillRectangle(&fillBrush, 375.0f, yPos + 2.0f, barW, 14.0f);

				wchar_t yBuf[32]{};
				swprintf_s(yBuf, L"%.2f", yl.averageGwa);
				g.DrawString(yBuf, -1, &fontBold, PointF(605.0f, yPos), &textBrush);

				yPos += 20.0f;
			}
		}
	}
}

