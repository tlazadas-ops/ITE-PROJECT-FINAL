// Phase7Ranking.cpp
// DFCAMCLP - Phase 7: Academic Ranking Module
// Provides Admin academic ranking and Student own academic ranking view.

#include "Phase1App.h"

#include <commctrl.h>
#include <algorithm>
#include <cwctype>
#include <sstream>
#include <iomanip>
#include <vector>

namespace dfcamclp
{
	namespace
	{
		void AssignPage(HWND control, HWND page)
		{
			SetPropW(control, L"DFCAMCLP_PAGE", page);
		}

		HWND RLabel(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND RButton(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"BUTTON", text,
				WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND REdit(HWND parent, HWND page, int id, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
				WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_BORDER,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			AssignPage(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND RCombo(HWND parent, HWND page, int id, int x, int y, int w, HFONT font,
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

		HWND RListView(HWND parent, HWND page, int id, int x, int y, int w, int h,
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

		std::wstring RComboText(HWND parent, int id)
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

		std::wstring ControlText(HWND parent, int id)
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

		std::wstring FormatGwa(double g)
		{
			if (g <= 0.0) return L"N/A";
			wchar_t buf[32]{};
			swprintf_s(buf, L"%.2f", g);
			return buf;
		}

		std::wstring AcademicStanding(double gwa)
		{
			if (gwa <= 0.0) return L"No Grades";
			if (gwa <= 1.49) return L"Excellent";
			if (gwa <= 1.99) return L"Very Good";
			if (gwa <= 2.49) return L"Good";
			if (gwa <= 2.99) return L"Satisfactory";
			if (gwa <= 3.00) return L"Passed";
			return L"Failed";
		}
	} // anonymous namespace

	// =========================================================================
	// Admin Academic Ranking Page
	// =========================================================================
	void Application::BuildAdminRankingPage(HWND parent)
	{
		RLabel(window_, parent, 6001, L"Academic Ranking", 260, 30, 400, 38, titleFont_);
		RLabel(window_, parent, 6002, L"Rank students by General Weighted Average (GWA) using saved grade records.", 260, 72, 700, 24, regularFont_);

		// Toolbar row: Search
		RLabel(window_, parent, 6003, L"Search:", 260, 116, 50, 20, regularFont_);
		rankingSearchEdit_ = REdit(window_, parent, IDC_RANKING_SEARCH, 315, 112, 220, 30, regularFont_);
		RButton(window_, parent, IDC_RANKING_SEARCH_BTN, L"Search", 540, 112, 70, 32, regularFont_);
		RButton(window_, parent, IDC_RANKING_CLEAR_SEARCH, L"Clear", 615, 112, 60, 32, regularFont_);

		// Filters row 1
		RLabel(window_, parent, 6004, L"Course:", 685, 116, 50, 20, regularFont_);
		rankingCourseFilter_ = RCombo(window_, parent, IDC_RANKING_COURSE_FILTER, 740, 112, 120, regularFont_,
			{ L"All Courses", L"BSIS", L"BSIT", L"BSCS", L"BA", L"HRM",
			  L"ENGINEERING", L"EDUC", L"CRIMINOLOGY", L"NURSING", L"FA" });

		RLabel(window_, parent, 6005, L"Year Level:", 870, 116, 65, 20, regularFont_);
		rankingYearFilter_ = RCombo(window_, parent, IDC_RANKING_YEAR_FILTER, 940, 112, 100, regularFont_,
			{ L"All Years", L"1st Year", L"2nd Year", L"3rd Year", L"4th Year" });

		RLabel(window_, parent, 6006, L"Semester:", 1050, 116, 60, 20, regularFont_);
		rankingSemFilter_ = RCombo(window_, parent, IDC_RANKING_SEM_FILTER, 1115, 112, 120, regularFont_,
			{ L"All Semesters", L"1st Semester", L"2nd Semester", L"Summer" });

		// Filters row 2
		RLabel(window_, parent, 6007, L"Academic Year:", 685, 152, 85, 20, regularFont_);
		rankingAcadYearFilter_ = RCombo(window_, parent, IDC_RANKING_ACADYEAR_FILTER, 775, 148, 130, regularFont_,
			{ L"All Years", L"2026-2027", L"2025-2026", L"2024-2025", L"2023-2024" });

		RLabel(window_, parent, 6008, L"Sort Order:", 915, 152, 65, 20, regularFont_);
		rankingSortOrder_ = RCombo(window_, parent, IDC_RANKING_SORT_ORDER, 985, 148, 150, regularFont_,
			{ L"GWA: Low to High (Best First)", L"GWA: High to Low" });

		RButton(window_, parent, IDC_RANKING_CLEAR_FILTERS, L"Clear Filters", 1140, 148, 105, 32, regularFont_);

		// Summary cards
		RLabel(window_, parent, 6009, L"Total Ranked", 272, 200, 110, 16, regularFont_);
		rankingStatTotal_ = RLabel(window_, parent, IDC_RANKING_STAT_TOTAL, L"0", 272, 218, 110, 32, headerFont_);

		RLabel(window_, parent, 6010, L"Top GWA", 402, 200, 90, 16, regularFont_);
		rankingStatTopGwa_ = RLabel(window_, parent, IDC_RANKING_STAT_TOP_GWA, L"0.00", 402, 218, 90, 32, headerFont_);

		RLabel(window_, parent, 6011, L"Average GWA", 512, 200, 100, 16, regularFont_);
		rankingStatAvgGwa_ = RLabel(window_, parent, IDC_RANKING_STAT_AVG_GWA, L"0.00", 512, 218, 100, 32, headerFont_);

		// Ranking table
		const wchar_t* cols[] = {
			L"Rank", L"Student ID", L"Student Name", L"Course / Program",
			L"Year Level", L"Section", L"GWA", L"Academic Status"
		};
		const int widths[] = { 55, 100, 170, 100, 75, 65, 65, 115 };

		rankingTable_ = RListView(window_, parent, IDC_RANKING_TABLE,
			260, 260, 745, 390, cols, widths, 8);

		rankingEmptyLabel_ = RLabel(window_, parent, IDC_RANKING_EMPTY_LABEL,
			L"No students with finalized grades found for the selected filters.",
			300, 420, 700, 30, mediumFont_);
		ShowWindow(rankingEmptyLabel_, SW_HIDE);
	}

	// =========================================================================
	// Student Academic Ranking Page
	// =========================================================================
	void Application::BuildStudentRankingPage(HWND parent)
	{
		RLabel(window_, parent, 6101, L"My Academic Ranking", 260, 30, 400, 38, titleFont_);
		RLabel(window_, parent, 6102, L"Your academic rank, GWA, and standing based on your saved grades.", 260, 72, 700, 24, regularFont_);

		// Filters
		RLabel(window_, parent, 6103, L"Semester:", 260, 116, 60, 20, regularFont_);
		stuRankSemFilter_ = RCombo(window_, parent, IDC_STURANK_SEM_FILTER, 325, 112, 140, regularFont_,
			{ L"All Semesters", L"1st Semester", L"2nd Semester", L"Summer" });

		RLabel(window_, parent, 6104, L"Academic Year:", 480, 116, 80, 20, regularFont_);
		stuRankAcadYearFilter_ = RCombo(window_, parent, IDC_STURANK_ACADYEAR_FILTER, 565, 112, 130, regularFont_,
			{ L"All Years", L"2026-2027", L"2025-2026", L"2024-2025", L"2023-2024" });

		RButton(window_, parent, IDC_STURANK_CLEAR_FILTERS, L"Clear Filters", 705, 112, 105, 32, regularFont_);

		// Summary cards
		RLabel(window_, parent, 6105, L"Your Rank", 272, 160, 100, 16, regularFont_);
		stuRankStatRank_ = RLabel(window_, parent, IDC_STURANK_STAT_RANK, L"--", 272, 178, 100, 32, headerFont_);

		RLabel(window_, parent, 6106, L"Your GWA", 400, 160, 100, 16, regularFont_);
		stuRankStatGwa_ = RLabel(window_, parent, IDC_STURANK_STAT_GWA, L"0.00", 400, 178, 100, 32, headerFont_);

		RLabel(window_, parent, 6107, L"Academic Standing", 530, 160, 120, 16, regularFont_);
		stuRankStatStanding_ = RLabel(window_, parent, IDC_STURANK_STAT_STANDING, L"--", 530, 178, 120, 32, headerFont_);

		// Grades table (read-only, shows grades that contribute to ranking)
		const wchar_t* cols[] = {
			L"Subject Code", L"Subject Description", L"Units", L"Grade",
			L"Semester", L"Academic Year", L"Remarks"
		};
		const int widths[] = { 120, 300, 75, 75, 120, 120, 90 };

		stuRankTable_ = RListView(window_, parent, IDC_STURANK_TABLE,
			260, 230, 920, 400, cols, widths, 7);

		stuRankEmpty_ = RLabel(window_, parent, IDC_STURANK_EMPTY_LABEL,
			L"No academic grades recorded for your student profile yet.",
			300, 400, 820, 30, mediumFont_);
		ShowWindow(stuRankEmpty_, SW_HIDE);

		RLabel(window_, parent, 6108, L"Note: Ranking is computed among all students with finalized grades for the selected semester and academic year.", 260, 650, 700, 22, regularFont_);
	}

	// =========================================================================
	// Ranking Computation (Admin)
	// =========================================================================
	std::vector<RankingEntry> Application::ComputeAdminRankings(
		const std::wstring& search,
		const std::wstring& course,
		const std::wstring& yearLevel,
		const std::wstring& semester,
		const std::wstring& academicYear)
	{
		std::vector<RankingEntry> result;

		auto allStudents = db_.LoadAll();
		if (allStudents.empty()) allStudents = store_.Students();

		bool hasSearch = !search.empty();
		bool hasCourse = !course.empty();
		bool hasYearLvl = !yearLevel.empty();
		bool hasSem = !semester.empty();
		bool hasYr = !academicYear.empty();

		for (const auto& s : allStudents)
		{
			// Apply student-level filters (search by ID or name, course, year level)
			if (hasSearch)
			{
				std::wstring lowerId = s.studentId;
				std::wstring lowerName = s.fullName;
				std::wstring lowerSearch = search;
				std::transform(lowerId.begin(), lowerId.end(), lowerId.begin(), towlower);
				std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), towlower);
				std::transform(lowerSearch.begin(), lowerSearch.end(), lowerSearch.begin(), towlower);
				if (lowerId.find(lowerSearch) == std::wstring::npos &&
					lowerName.find(lowerSearch) == std::wstring::npos)
					continue;
			}
			if (hasCourse && s.program != course) continue;
			if (hasYearLvl && s.yearLevel != yearLevel) continue;

			// Get grades for this student (filtered by semester / academic year)
			auto grades = db_.GetGrades(s.studentId, semester, academicYear);
			double totalUnits = 0.0;
			double gwa = db_.ComputeGWA(grades, totalUnits);

			// Only include students with valid finalized grades
			if (totalUnits <= 0.0001) continue;

			RankingEntry entry;
			entry.studentId      = s.studentId;
			entry.studentName    = s.fullName;
			entry.program        = s.program;
			entry.yearLevel      = s.yearLevel;
			entry.section        = s.section;
			entry.academicStatus = s.academicStatus;
			entry.gwa            = gwa;
			entry.totalUnits     = totalUnits;
			result.push_back(entry);
		}

		// Sort by GWA ascending (lowest GWA = best performance = Rank 1)
		std::sort(result.begin(), result.end(),
			[](const RankingEntry& a, const RankingEntry& b) {
				if (a.gwa != b.gwa) return a.gwa < b.gwa;
				return a.studentId < b.studentId;
			});

		// Assign ranks with tie handling (standard competition ranking: 1, 2, 2, 4)
		for (size_t i = 0; i < result.size(); ++i)
		{
			if (i > 0 && result[i].gwa == result[i - 1].gwa)
				result[i].rank = result[i - 1].rank;
			else
				result[i].rank = static_cast<int>(i) + 1;
		}

		return result;
	}

	// =========================================================================
	// Navigation
	// =========================================================================
	void Application::ShowAdminRankingPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_,
				L"Access denied. Administrator privileges are required for Academic Ranking.",
				L"Access Control", MB_ICONWARNING);
			return;
		}
		ShowPage(pageRanking_);
		RefreshAdminRankingTable();
	}

	void Application::ShowStudentRankingPage()
	{
		if (!hasCurrentAccount_)
		{
			ShowLoginPage();
			return;
		}
		ShowPage(pageStudentRanking_);
		RefreshStudentRankingTable();
	}

	// =========================================================================
	// Admin Ranking Table Refresh
	// =========================================================================
	void Application::RefreshAdminRankingTable()
	{
		if (!rankingTable_) return;

		ListView_DeleteAllItems(rankingTable_);

		std::wstring search    = ControlText(window_, IDC_RANKING_SEARCH);
		std::wstring course    = RComboText(window_, IDC_RANKING_COURSE_FILTER);
		std::wstring yearLevel = RComboText(window_, IDC_RANKING_YEAR_FILTER);
		std::wstring semester  = RComboText(window_, IDC_RANKING_SEM_FILTER);
		std::wstring acadYear  = RComboText(window_, IDC_RANKING_ACADYEAR_FILTER);

		auto ranked = ComputeAdminRankings(search, course, yearLevel, semester, acadYear);

		// Apply sort order
		bool sortDescending = false;
		HWND sortCombo = GetDlgItem(window_, IDC_RANKING_SORT_ORDER);
		if (sortCombo)
		{
			int sel = static_cast<int>(SendMessageW(sortCombo, CB_GETCURSEL, 0, 0));
			sortDescending = (sel == 1); // "GWA: High to Low"
		}

		if (sortDescending)
			std::reverse(ranked.begin(), ranked.end());

		// Populate ListView
		int displayed = 0;
		for (const auto& entry : ranked)
		{
			LVITEMW item{};
			item.mask = LVIF_TEXT | LVIF_PARAM;
			item.iItem = displayed;
			std::wstring rankText = std::to_wstring(entry.rank);
			item.pszText = rankText.data();
			ListView_InsertItem(rankingTable_, &item);
			ListView_SetItemText(rankingTable_, displayed, 0, rankText.data());

			ListView_SetItemText(rankingTable_, displayed, 1, const_cast<LPWSTR>(entry.studentId.c_str()));
			ListView_SetItemText(rankingTable_, displayed, 2, const_cast<LPWSTR>(entry.studentName.c_str()));
			ListView_SetItemText(rankingTable_, displayed, 3, const_cast<LPWSTR>(entry.program.c_str()));
			ListView_SetItemText(rankingTable_, displayed, 4, const_cast<LPWSTR>(entry.yearLevel.c_str()));
			ListView_SetItemText(rankingTable_, displayed, 5, const_cast<LPWSTR>(entry.section.c_str()));
			ListView_SetItemText(rankingTable_, displayed, 6, const_cast<LPWSTR>(FormatGwa(entry.gwa).c_str()));
			ListView_SetItemText(rankingTable_, displayed, 7, const_cast<LPWSTR>(entry.academicStatus.c_str()));

			++displayed;
		}

		// Summary cards
		if (!ranked.empty())
		{
			wchar_t buf[32]{};
			swprintf_s(buf, L"%d", static_cast<int>(ranked.size()));
			SetWindowTextW(rankingStatTotal_, buf);

			double topGwa = ranked.front().gwa;
			swprintf_s(buf, L"%.2f", topGwa);
			SetWindowTextW(rankingStatTopGwa_, buf);

			double sumGwa = 0.0;
			for (const auto& e : ranked) sumGwa += e.gwa;
			double avgGwa = sumGwa / static_cast<double>(ranked.size());
			swprintf_s(buf, L"%.2f", avgGwa);
			SetWindowTextW(rankingStatAvgGwa_, buf);
		}
		else
		{
			SetWindowTextW(rankingStatTotal_, L"0");
			SetWindowTextW(rankingStatTopGwa_, L"0.00");
			SetWindowTextW(rankingStatAvgGwa_, L"0.00");
		}

		// Empty state
		if (rankingEmptyLabel_)
		{
			if (ranked.empty())
			{
				SetWindowTextW(rankingEmptyLabel_, L"No students with finalized grades found for the selected filters.");
				ShowWindow(rankingEmptyLabel_, SW_SHOW);
			}
			else
			{
				ShowWindow(rankingEmptyLabel_, SW_HIDE);
			}
		}
	}

	// =========================================================================
	// Student Ranking Table Refresh
	// =========================================================================
	void Application::RefreshStudentRankingTable()
	{
		if (!stuRankTable_) return;
		ListView_DeleteAllItems(stuRankTable_);

		std::wstring studentId = currentAccount_.linkedStudentId;
		if (studentId.empty())
		{
			if (stuRankEmpty_)
			{
				SetWindowTextW(stuRankEmpty_, L"Your account is not linked to a verified student record.");
				ShowWindow(stuRankEmpty_, SW_SHOW);
			}
			SetWindowTextW(stuRankStatRank_, L"--");
			SetWindowTextW(stuRankStatGwa_, L"0.00");
			SetWindowTextW(stuRankStatStanding_, L"--");
			return;
		}

		std::wstring semester  = RComboText(window_, IDC_STURANK_SEM_FILTER);
		std::wstring acadYear  = RComboText(window_, IDC_STURANK_ACADYEAR_FILTER);

		// Get the student's own grades
		auto grades = db_.GetGrades(studentId, semester, acadYear);
		double totalUnits = 0.0;
		double gwa = db_.ComputeGWA(grades, totalUnits);

		// Compute the student's rank among all students in the same context
		auto allRanked = ComputeAdminRankings(L"", L"", L"", semester, acadYear);

		int studentRank = 0;
		bool found = false;
		for (const auto& entry : allRanked)
		{
			if (entry.studentId == studentId)
			{
				studentRank = entry.rank;
				found = true;
				break;
			}
		}

		// Display summary
		wchar_t buf[32]{};
		if (found)
			swprintf_s(buf, L"%d", studentRank);
		else
			swprintf_s(buf, L"--");
		SetWindowTextW(stuRankStatRank_, buf);

		SetWindowTextW(stuRankStatGwa_, FormatGwa(gwa).c_str());
		SetWindowTextW(stuRankStatStanding_, AcademicStanding(gwa).c_str());

		// Populate grades table (read-only, grades contributing to ranking)
		for (size_t row = 0; row < grades.size(); ++row)
		{
			const auto& g = grades[row];
			LVITEMW item{};
			item.mask = LVIF_TEXT;
			item.iItem = static_cast<int>(row);
			item.pszText = const_cast<LPWSTR>(g.subjectCode.c_str());
			ListView_InsertItem(stuRankTable_, &item);

			ListView_SetItemText(stuRankTable_, static_cast<int>(row), 1, const_cast<LPWSTR>(g.subjectName.c_str()));

			wchar_t ub[32]{};
			swprintf_s(ub, (g.units == static_cast<int>(g.units)) ? L"%.1f" : L"%.2f", g.units);
			ListView_SetItemText(stuRankTable_, static_cast<int>(row), 2, const_cast<LPWSTR>(ub));

			std::wstring gradeStr = FormatGwa(g.grade);
			ListView_SetItemText(stuRankTable_, static_cast<int>(row), 3, const_cast<LPWSTR>(gradeStr.c_str()));

			ListView_SetItemText(stuRankTable_, static_cast<int>(row), 4, const_cast<LPWSTR>(g.semester.c_str()));
			ListView_SetItemText(stuRankTable_, static_cast<int>(row), 5, const_cast<LPWSTR>(g.academicYear.c_str()));

			std::wstring remarksStr;
			if (g.grade <= 0.0) remarksStr = L"-";
			else if (g.grade <= 3.00) remarksStr = L"Passed";
			else remarksStr = L"Failed";
			ListView_SetItemText(stuRankTable_, static_cast<int>(row), 6, const_cast<LPWSTR>(remarksStr.c_str()));
		}

		// Empty state
		if (stuRankEmpty_)
		{
			if (grades.empty())
			{
				SetWindowTextW(stuRankEmpty_, L"No academic grades recorded for your student profile yet.");
				ShowWindow(stuRankEmpty_, SW_SHOW);
			}
			else
			{
				ShowWindow(stuRankEmpty_, SW_HIDE);
			}
		}
	}
} // namespace dfcamclp
