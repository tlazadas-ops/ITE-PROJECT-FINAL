// Phase12Teacher.cpp
// DFCAMCLP - Phase 12: Modern Teacher Dashboard, Subject Assignments, Student Matching & Admin Approval Workflow
#include "Phase1App.h"

#include <commctrl.h>
#include <commdlg.h>
#include <algorithm>
#include <vector>
#include <string>
#include <set>
#include <map>

namespace dfcamclp
{
	namespace
	{
		void SetPageProp(HWND control, HWND page)
		{
			SetPropW(control, L"DFCAMCLP_PAGE", page);
		}

		HWND T_Label(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			SetPageProp(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND T_Button(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			SetPageProp(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND T_Edit(HWND parent, HWND page, int id, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			SetPageProp(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND T_Combo(HWND parent, HWND page, int id, int x, int y, int w, HFONT font)
		{
			HWND c = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
				x, y, w, 220, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			SetPageProp(c, page);
			SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return c;
		}

		HWND T_ListView(HWND parent, HWND page, int id, int x, int y, int w, int h,
			const wchar_t* const* cols, const int* widths, int colCount)
		{
			HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
				WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
				x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
				GetModuleHandleW(nullptr), nullptr);
			SetPageProp(lv, page);
			ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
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

		// Helper to find subject name by code from existing grades
		std::wstring LookupSubjectName(StudentDatabase& db, const std::wstring& subjectCode)
		{
			auto allStudents = db.LoadAll();
			for (const auto& s : allStudents)
			{
				auto grades = db.GetGrades(s.studentId);
				for (const auto& g : grades)
				{
					if (ToLower(g.subjectCode) == ToLower(subjectCode) && !g.subjectName.empty())
					{
						return g.subjectName;
					}
				}
			}
			if (ToLower(subjectCode) == L"ite103") return L"Data Structure and Algoritm Analysis";
			if (ToLower(subjectCode) == L"ite105") return L"Web Application and Design";
			if (ToLower(subjectCode) == L"ge103") return L"The Contemporary World";
			if (ToLower(subjectCode) == L"ge106") return L"Science, Technology and Society";
			if (ToLower(subjectCode) == L"dm101") return L"Organization and Management Concepts";
			if (ToLower(subjectCode) == L"is103") return L"IT Infrastructure and Network Technologies";
			if (ToLower(subjectCode) == L"pe113") return L"Physical Education 3";
			return subjectCode;
		}

		// Normalize sections by stripping leading zeros from numeric dash-separated parts (e.g. "02-04" -> "2-04")
		std::wstring NormalizeSection(const std::wstring& sec)
		{
			std::wstring result;
			std::wstring part;
			for (size_t i = 0; i <= sec.size(); ++i)
			{
				wchar_t c = (i < sec.size()) ? sec[i] : L'\0';
				if (c == L'-' || c == L'\0')
				{
					size_t start = 0;
					while (start + 1 < part.size() && part[start] == L'0' && iswdigit(part[start + 1]))
						++start;
					result += part.substr(start);
					if (c == L'-') result += L'-';
					part.clear();
				}
				else
				{
					part += c;
				}
			}
			return ToLower(result);
		}

		// Count students in given section
		int CountStudentsInSection(StudentDatabase& db, const std::wstring& section)
		{
			std::wstring normSec = NormalizeSection(section);
			int count = 0;
			for (const auto& s : db.LoadAll())
			{
				if (NormalizeSection(s.section) == normSec) count++;
			}
			return count;
		}
	}

	// =========================================================================
	// Build Pages
	// =========================================================================
	void Application::BuildTeacherDashboardPage(HWND parent)
	{
		// Top Bar Header
		T_Label(window_, parent, 9201, L"My Assigned Subjects", 255, 26, 500, 38, titleFont_);
		T_Label(window_, parent, 9202, L"View your assigned subjects and manage student grades.", 258, 68, 600, 24, regularFont_);

		// Top Right: Teacher profile badge
		T_Label(window_, parent, 9291, L"Teacher Account", 980, 28, 200, 22, mediumFont_);
		T_Label(window_, parent, 9292, L"Instructor", 980, 52, 200, 18, regularFont_);

		// 4 Summary Cards (Row at y = 105, h = 76)
		// Card 1: Assigned Subjects (Blue)
		T_Label(window_, parent, 9203, L"Assigned Subjects", 310, 142, 150, 20, regularFont_);
		T_Label(window_, parent, 9204, L"0", 310, 114, 150, 32, titleFont_);

		// Card 2: Total Students (Green)
		T_Label(window_, parent, 9205, L"Total Students", 545, 142, 150, 20, regularFont_);
		T_Label(window_, parent, 9206, L"0", 545, 114, 150, 32, titleFont_);

		// Card 3: Current Semester (Purple)
		T_Label(window_, parent, 9215, L"Current Semester", 780, 142, 150, 20, regularFont_);
		T_Label(window_, parent, 9207, L"1st Sem", 780, 114, 150, 32, titleFont_);

		// Card 4: Academic Year (Amber)
		T_Label(window_, parent, 9216, L"Academic Year", 1015, 142, 160, 20, regularFont_);
		T_Label(window_, parent, 9208, L"AY 2025\x2013" L"2026", 1015, 114, 160, 32, titleFont_);

		// Left Panel: Assigned Subjects Card
		T_Label(window_, parent, 9210, L"Assigned Subjects", 270, 206, 260, 26, headerFont_);

		// Search Box on top right of table card
		T_Label(window_, parent, 9211, L"Search:", 600, 209, 60, 22, regularFont_);
		teacherSearchEdit_ = T_Edit(window_, parent, IDC_TEACHER_SEARCH_EDIT, 665, 205, 165, 26, regularFont_);

		// Table: Assigned Subjects
		const wchar_t* aCols[] = { L"Subject Code", L"Subject Name", L"Section", L"Semester", L"Students", L"Action" };
		const int aWidths[] = { 100, 185, 85, 85, 75, 60 };
		teacherAssignTable_ = T_ListView(window_, parent, IDC_TEACHER_ASSIGN_TABLE, 265, 242, 575, 395, aCols, aWidths, 6);
		ListView_SetBkColor(teacherAssignTable_, RGB(13, 25, 48));
		ListView_SetTextBkColor(teacherAssignTable_, RGB(13, 25, 48));
		ListView_SetTextColor(teacherAssignTable_, RGB(226, 232, 240));

		// Right Panel: Subject Details Card
		T_Label(window_, parent, 9250, L"Subject Details", 880, 206, 280, 26, headerFont_);

		// Inner Hero Banner (Subject Name & Code)
		teacherDetailName_ = T_Label(window_, parent, 9261, L"Select a Subject", 890, 250, 270, 38, mediumFont_);
		teacherDetailCode_ = T_Label(window_, parent, 9262, L"---", 890, 288, 270, 24, headerFont_);

		// Details rows
		T_Label(window_, parent, 9271, L"Section:", 890, 330, 110, 22, regularFont_);
		teacherDetailSection_ = T_Label(window_, parent, 9281, L"---", 1000, 330, 160, 22, mediumFont_);

		T_Label(window_, parent, 9272, L"Semester:", 890, 360, 110, 22, regularFont_);
		teacherDetailSem_ = T_Label(window_, parent, 9282, L"---", 1000, 360, 160, 22, regularFont_);

		T_Label(window_, parent, 9273, L"Academic Year:", 890, 390, 110, 22, regularFont_);
		teacherDetailAY_ = T_Label(window_, parent, 9283, L"---", 1000, 390, 160, 22, regularFont_);

		T_Label(window_, parent, 9274, L"Total Students:", 890, 420, 110, 22, regularFont_);
		teacherDetailStudents_ = T_Label(window_, parent, 9284, L"0", 1000, 420, 160, 22, mediumFont_);

		// Buttons in Subject Details
		teacherManageGradesBtn_ = T_Button(window_, parent, IDC_TEACHER_MANAGE_GRADES_BTN,
			L"\x270F  Manage Grades", 880, 475, 290, 40, mediumFont_);
		T_Button(window_, parent, IDC_TEACHER_MANAGE_SUBJ_BTN,
			L"\x2699  Manage Teacher Subjects", 880, 525, 290, 36, regularFont_);

		// Bottom Info Banner
		T_Label(window_, parent, 9295,
			L"\x2139  Note: You can only view and edit grades for students enrolled in your assigned subjects.",
			270, 666, 900, 24, regularFont_);
	}

	void Application::BuildTeacherStudentsPage(HWND parent)
	{
		// Top Header
		T_Button(window_, parent, IDC_TEACHER_STUDENTS_BACK_BTN, L"\x2190 Back to Assigned Subjects", 255, 24, 220, 36, regularFont_);
		T_Label(window_, parent, 9601, L"Student Grades Management", 495, 22, 500, 36, titleFont_);
		T_Label(window_, parent, 9602, L"View enrolled students and submit grade entries or change requests for Admin approval.", 498, 58, 680, 22, regularFont_);

		// Left Card: Enrolled Students in this Section
		T_Label(window_, parent, 9610, L"Enrolled Students in Section", 270, 105, 360, 26, headerFont_);

		const wchar_t* sCols[] = { L"Student ID", L"Full Name", L"Program", L"Section", L"Current Grade", L"Status" };
		const int sWidths[] = { 95, 175, 75, 65, 95, 105 };
		teacherStudentsTable_ = T_ListView(window_, parent, IDC_TEACHER_STUDENTS_TABLE, 265, 140, 575, 540, sCols, sWidths, 6);
		ListView_SetBkColor(teacherStudentsTable_, RGB(13, 25, 48));
		ListView_SetTextBkColor(teacherStudentsTable_, RGB(13, 25, 48));
		ListView_SetTextColor(teacherStudentsTable_, RGB(226, 232, 240));

		// Right Card: Submit Official Grade Request
		T_Label(window_, parent, 9620, L"\x270F  Submit Grade Request", 880, 105, 280, 26, headerFont_);
		T_Label(window_, parent, 9623, L"All submissions require Admin approval before official records are modified.", 880, 133, 290, 36, regularFont_);

		T_Label(window_, parent, 9624, L"Selected Student:", 880, 180, 280, 20, regularFont_);
		teacherGradeTargetStudent_ = T_Label(window_, parent, 9621, L"(Click a student from table)", 880, 202, 290, 26, mediumFont_);

		T_Label(window_, parent, 9625, L"Current Official Grade:", 880, 240, 280, 20, regularFont_);
		teacherGradeCurrentVal_ = T_Label(window_, parent, 9622, L"---", 880, 262, 290, 24, headerFont_);

		T_Label(window_, parent, 9626, L"Proposed Grade (1.00 - 5.00, INC, DRP):", 880, 300, 290, 20, regularFont_);
		teacherGradeProposedEdit_ = T_Edit(window_, parent, IDC_TEACHER_STUDENT_PROPOSED_GRADE, 880, 324, 290, 32, regularFont_);

		T_Label(window_, parent, 9627, L"Reason for Entry / Correction:", 880, 370, 290, 20, regularFont_);
		teacherGradeReasonEdit_ = T_Edit(window_, parent, IDC_TEACHER_STUDENT_REASON, 880, 394, 290, 50, regularFont_);

		T_Button(window_, parent, IDC_TEACHER_STUDENT_SUBMIT_REQ, L"Submit Request to Admin", 880, 465, 290, 42, mediumFont_);

		teacherGradeMsgLabel_ = T_Label(window_, parent, 9628, L"", 880, 525, 290, 60, regularFont_);
	}

	void Application::BuildTeacherChangePassPage(HWND parent)
	{
		T_Label(window_, parent, 9701, L"Change Password", 255, 26, 500, 38, titleFont_);
		T_Label(window_, parent, 9702, L"Update your teacher account password.", 258, 68, 600, 24, regularFont_);

		T_Label(window_, parent, 9703, L"Account Security", 275, 120, 300, 24, headerFont_);
		T_Label(window_, parent, 9704, L"Current Password", 275, 160, 240, 20, regularFont_);
		HWND curEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_PASSWORD,
			275, 184, 410, 32, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TEACHER_CHANGEPASS_CURRENT)),
			GetModuleHandleW(nullptr), nullptr);
		SetPageProp(curEdit, parent);
		SendMessageW(curEdit, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);

		T_Label(window_, parent, 9705, L"New Password (min. 8 characters)", 275, 230, 300, 20, regularFont_);
		HWND newEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_PASSWORD,
			275, 254, 410, 32, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TEACHER_CHANGEPASS_NEW)),
			GetModuleHandleW(nullptr), nullptr);
		SetPageProp(newEdit, parent);
		SendMessageW(newEdit, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);

		T_Label(window_, parent, 9706, L"Confirm New Password", 275, 300, 300, 20, regularFont_);
		HWND confEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_PASSWORD,
			275, 324, 410, 32, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TEACHER_CHANGEPASS_CONFIRM)),
			GetModuleHandleW(nullptr), nullptr);
		SetPageProp(confEdit, parent);
		SendMessageW(confEdit, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);

		T_Button(window_, parent, IDC_TEACHER_CHANGEPASS_SAVE, L"Update Password", 275, 380, 195, 38, mediumFont_);
		T_Button(window_, parent, IDC_TEACHER_CHANGEPASS_CANCEL, L"Back to Dashboard", 490, 380, 195, 38, regularFont_);
	}

	void Application::BuildTeacherManagementPage(HWND parent)
	{
		T_Label(window_, parent, 9301, L"Teacher Account Management", 255, 28, 600, 38, titleFont_);
		T_Label(window_, parent, 9302, L"Create teacher accounts, view profiles, edit details, and manage assignments.", 260, 72, 700, 24, regularFont_);

		const wchar_t* tCols[] = { L"Teacher ID", L"Full Name", L"Email", L"Department", L"Status" };
		const int tWidths[] = { 100, 180, 180, 130, 80 };
		teacherListTable_ = T_ListView(window_, parent, IDC_TEACHER_LIST_TABLE, 260, 115, 680, 540, tCols, tWidths, 5);

		// Action Buttons on Right
		T_Button(window_, parent, IDC_TEACHER_VIEW_BTN, L"View Teacher Profile", 960, 115, 200, 36, mediumFont_);
		T_Button(window_, parent, IDC_TEACHER_EDIT_BTN, L"Edit Teacher Info", 960, 160, 200, 36, regularFont_);
		T_Button(window_, parent, IDC_TEACHER_STATUS_TOGGLE, L"Activate / Deactivate", 960, 205, 200, 36, regularFont_);
		T_Button(window_, parent, IDC_TEACHER_RESET_PASS_BTN, L"Reset Password", 960, 250, 200, 36, regularFont_);
		T_Button(window_, parent, IDC_TEACHER_ADD_BTN, L"Add New Teacher", 960, 295, 200, 36, regularFont_);
	}

	void Application::BuildTeacherFormPage(HWND parent)
	{
		T_Label(window_, parent, 9501, L"Teacher Profile & Edit", 255, 28, 600, 38, titleFont_);
		T_Label(window_, parent, 9502, L"View or modify teacher profile information and class assignments.", 260, 72, 700, 24, regularFont_);

		// Left Column: Teacher Details Form
		T_Label(window_, parent, 9503, L"Teacher ID (Permanent)", 260, 115, 200, 20, regularFont_);
		HWND idEdit = T_Edit(window_, parent, IDC_TEACHER_FORM_ID, 260, 138, 260, 32, regularFont_);
		EnableWindow(idEdit, FALSE); // Permanent

		T_Label(window_, parent, 9504, L"Employee ID", 540, 115, 180, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_FORM_EMP_ID, 540, 138, 200, 32, regularFont_);

		T_Label(window_, parent, 9505, L"Full Name", 260, 180, 200, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_FORM_NAME, 260, 203, 480, 32, regularFont_);

		T_Label(window_, parent, 9506, L"Username", 260, 245, 200, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_FORM_USERNAME, 260, 268, 230, 32, regularFont_);

		T_Label(window_, parent, 9507, L"Account Status", 510, 245, 180, 20, regularFont_);
		HWND stCombo = T_Combo(window_, parent, IDC_TEACHER_FORM_STATUS, 510, 268, 230, regularFont_);
		SendMessageW(stCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Active"));
		SendMessageW(stCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Inactive"));

		T_Label(window_, parent, 9508, L"Email Address", 260, 310, 200, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_FORM_EMAIL, 260, 333, 480, 32, regularFont_);

		T_Label(window_, parent, 9509, L"Contact Number", 260, 375, 200, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_FORM_CONTACT, 260, 398, 480, 32, regularFont_);

		T_Label(window_, parent, 9510, L"Department", 260, 440, 200, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_FORM_DEPT, 260, 463, 230, 32, regularFont_);

		T_Label(window_, parent, 9511, L"Specialization", 510, 440, 200, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_FORM_SPEC, 510, 463, 230, 32, regularFont_);

		T_Button(window_, parent, IDC_TEACHER_FORM_SAVE_BTN, L"Save Changes", 260, 520, 180, 38, mediumFont_);
		T_Button(window_, parent, IDC_TEACHER_FORM_CANCEL_BTN, L"Back to Teachers", 460, 520, 180, 38, regularFont_);

		// Right Column: Assigned Subjects & Sections
		T_Label(window_, parent, 9520, L"Assigned Subjects & Sections", 760, 115, 400, 24, headerFont_);
		const wchar_t* asgCols[] = { L"ID", L"Subject", L"Section", L"Academic Year", L"Sem" };
		const int asgWidths[] = { 45, 95, 80, 100, 80 };
		teacherFormAssignTable_ = T_ListView(window_, parent, IDC_TEACHER_ASSIGN_TABLE, 760, 145, 410, 310, asgCols, asgWidths, 5);

		T_Label(window_, parent, 9521, L"Add Class Assignment:", 760, 468, 200, 20, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_ASSIGN_ADD_SUBJ, 760, 492, 110, 32, regularFont_);
		T_Edit(window_, parent, IDC_TEACHER_ASSIGN_ADD_SEC, 880, 492, 100, 32, regularFont_);
		T_Button(window_, parent, IDC_TEACHER_ASSIGN_ADD_BTN, L"Add Assignment", 990, 492, 130, 32, regularFont_);
		T_Button(window_, parent, IDC_TEACHER_ASSIGN_DEL_BTN, L"Remove Selected", 760, 532, 160, 32, regularFont_);
	}

	void Application::BuildAdminApprovalPage(HWND parent)
	{
		T_Label(window_, parent, 9401, L"Teacher Approval Requests", 255, 28, 600, 38, titleFont_);
		T_Label(window_, parent, 9402, L"Review and verify official record edit requests submitted by teachers.", 260, 72, 700, 24, regularFont_);

		const wchar_t* reqCols[] = { L"Req ID", L"Teacher", L"Student ID", L"Module/Type", L"Proposed Values", L"Reason", L"Status", L"Submitted" };
		const int reqWidths[] = { 55, 120, 85, 110, 120, 130, 75, 110 };
		adminReqTable_ = T_ListView(window_, parent, IDC_ADMIN_REQ_TABLE, 260, 115, 820, 420, reqCols, reqWidths, 8);

		T_Label(window_, parent, 9403, L"Admin Review Remarks", 260, 550, 250, 20, regularFont_);
		T_Edit(window_, parent, IDC_ADMIN_REQ_REMARKS, 260, 575, 520, 32, regularFont_);

		T_Button(window_, parent, IDC_ADMIN_REQ_APPROVE_BTN, L"Approve Request", 800, 575, 140, 34, mediumFont_);
		T_Button(window_, parent, IDC_ADMIN_REQ_REJECT_BTN, L"Reject Request", 950, 575, 130, 34, regularFont_);
	}

	// =========================================================================
	// Navigation & Refresh
	// =========================================================================
	void Application::ShowTeacherDashboardPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Teacher) return;
		ShowPage(pageTeacherDashboard_);
		RefreshTeacherDashboard();
	}

	void Application::ShowTeacherChangePassPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Teacher) return;
		ShowPage(pageTeacherChangePass_);
		SetDlgItemTextW(window_, IDC_TEACHER_CHANGEPASS_CURRENT, L"");
		SetDlgItemTextW(window_, IDC_TEACHER_CHANGEPASS_NEW, L"");
		SetDlgItemTextW(window_, IDC_TEACHER_CHANGEPASS_CONFIRM, L"");
		SetFocus(GetDlgItem(window_, IDC_TEACHER_CHANGEPASS_CURRENT));
	}

	void Application::HandleTeacherChangePassword()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Teacher) return;

		std::wstring curPass, newPass, confPass;
		GetText(window_, IDC_TEACHER_CHANGEPASS_CURRENT, curPass);
		GetText(window_, IDC_TEACHER_CHANGEPASS_NEW, newPass);
		GetText(window_, IDC_TEACHER_CHANGEPASS_CONFIRM, confPass);

		if (curPass.empty() || newPass.empty() || confPass.empty())
		{
			MessageBoxW(window_, L"Please fill in your current password, new password, and confirmation.", L"Change Password", MB_ICONWARNING);
			return;
		}
		if (!VerifyPassword(curPass, currentAccount_.passwordSalt, currentAccount_.passwordHash))
		{
			MessageBoxW(window_, L"Your current password is incorrect.", L"Change Password", MB_ICONWARNING);
			return;
		}
		if (newPass.size() < 8)
		{
			MessageBoxW(window_, L"New password must be at least 8 characters long.", L"Change Password", MB_ICONWARNING);
			return;
		}
		if (newPass != confPass)
		{
			MessageBoxW(window_, L"New password and confirmation do not match.", L"Change Password", MB_ICONWARNING);
			return;
		}
		if (newPass == curPass)
		{
			MessageBoxW(window_, L"New password must be different from your current password.", L"Change Password", MB_ICONWARNING);
			return;
		}

		std::wstring salt, hash, err;
		if (!HashPassword(newPass, salt, hash, err))
		{
			MessageBoxW(window_, err.c_str(), L"Change Password", MB_ICONERROR);
			return;
		}

		currentAccount_.passwordSalt = salt;
		currentAccount_.passwordHash = hash;
		if (!store_.UpdateAccount(currentAccount_, err))
		{
			MessageBoxW(window_, err.c_str(), L"Change Password", MB_ICONERROR);
			return;
		}

		RecordActivity(currentAccount_, L"Changed Password", L"Teacher Portal", L"Teacher updated their own account password");
		MessageBoxW(window_, L"Your password has been updated successfully.", L"Password Updated", MB_ICONINFORMATION);
		ShowTeacherDashboardPage();
	}

	void Application::ShowTeacherStudentsPage(const TeacherAssignmentRecord& assignment)
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Teacher) return;
		teacherActiveAssignment_ = assignment;
		ShowPage(pageTeacherStudents_);

		// Update subtitle
		std::wstring subjName = LookupSubjectName(db_, assignment.subjectCode);
		std::wstring subTitle = assignment.subjectCode + L" (" + subjName + L") | Section: "
			+ assignment.section + L" | " + assignment.semester + L" " + assignment.academicYear;
		SetDlgItemTextW(window_, 9602, subTitle.c_str());

		RefreshTeacherEnrolledStudents();
	}

	void Application::ShowTeacherManagementPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		ShowPage(pageTeacherManagement_);
		RefreshTeacherManagement();
	}

	void Application::ShowAdminApprovalPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		ShowPage(pageAdminApproval_);
		RefreshAdminApproval();
	}

	void Application::ShowTeacherFormPage(const std::wstring& teacherId, bool isEdit)
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		selectedTeacherId_ = teacherId;
		teacherFormIsEdit_ = isEdit;
		ShowPage(pageTeacherForm_);

		const auto* prof = db_.FindTeacherById(teacherId);
		Account* acc = nullptr;
		for (auto& a : const_cast<std::vector<Account>&>(store_.Accounts()))
		{
			if (a.accountId == teacherId) { acc = &a; break; }
		}

		SetDlgItemTextW(window_, IDC_TEACHER_FORM_ID, teacherId.c_str());
		SetDlgItemTextW(window_, IDC_TEACHER_FORM_EMP_ID, prof ? prof->employeeId.c_str() : L"");
		SetDlgItemTextW(window_, IDC_TEACHER_FORM_NAME, prof ? prof->fullName.c_str() : L"");
		SetDlgItemTextW(window_, IDC_TEACHER_FORM_USERNAME, acc ? acc->username.c_str() : L"");
		SetDlgItemTextW(window_, IDC_TEACHER_FORM_EMAIL, prof ? prof->email.c_str() : L"");
		SetDlgItemTextW(window_, IDC_TEACHER_FORM_CONTACT, prof ? prof->contactNumber.c_str() : L"");
		SetDlgItemTextW(window_, IDC_TEACHER_FORM_DEPT, prof ? prof->department.c_str() : L"");
		SetDlgItemTextW(window_, IDC_TEACHER_FORM_SPEC, prof ? prof->specialization.c_str() : L"");

		HWND stCombo = GetDlgItem(window_, IDC_TEACHER_FORM_STATUS);
		std::wstring status = prof ? prof->status : L"Active";
		SendMessageW(stCombo, CB_SETCURSEL, status == L"Inactive" ? 1 : 0, 0);

		// Enable or disable fields based on isEdit mode
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_FORM_EMP_ID), isEdit);
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_FORM_NAME), isEdit);
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_FORM_USERNAME), isEdit);
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_FORM_EMAIL), isEdit);
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_FORM_CONTACT), isEdit);
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_FORM_DEPT), isEdit);
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_FORM_SPEC), isEdit);
		EnableWindow(stCombo, isEdit);
		ShowWindow(GetDlgItem(window_, IDC_TEACHER_FORM_SAVE_BTN), isEdit ? SW_SHOW : SW_HIDE);

		RefreshTeacherFormAssignments();
	}

	void Application::RefreshTeacherFormAssignments()
	{
		if (!teacherFormAssignTable_ || selectedTeacherId_.empty()) return;
		ListView_DeleteAllItems(teacherFormAssignTable_);

		auto assignments = db_.GetTeacherAssignments(selectedTeacherId_);
		for (size_t i = 0; i < assignments.size(); ++i)
		{
			const auto& a = assignments[i];
			LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = static_cast<int>(i);
			std::wstring idStr = std::to_wstring(a.assignmentId);
			item.pszText = const_cast<LPWSTR>(idStr.c_str());
			ListView_InsertItem(teacherFormAssignTable_, &item);
			ListView_SetItemText(teacherFormAssignTable_, static_cast<int>(i), 1, const_cast<LPWSTR>(a.subjectCode.c_str()));
			ListView_SetItemText(teacherFormAssignTable_, static_cast<int>(i), 2, const_cast<LPWSTR>(a.section.c_str()));
			ListView_SetItemText(teacherFormAssignTable_, static_cast<int>(i), 3, const_cast<LPWSTR>(a.academicYear.c_str()));
			ListView_SetItemText(teacherFormAssignTable_, static_cast<int>(i), 4, const_cast<LPWSTR>(a.semester.c_str()));
		}
	}

	void Application::UpdateTeacherDetailPanel(int assignIndex)
	{
		if (assignIndex < 0 || assignIndex >= static_cast<int>(teacherCurrentAssignments_.size()))
		{
			teacherActiveAssignment_ = TeacherAssignmentRecord{};
			SetDlgItemTextW(window_, 9261, L"Select a Subject");
			SetDlgItemTextW(window_, 9262, L"---");
			SetDlgItemTextW(window_, 9281, L"---");
			SetDlgItemTextW(window_, 9282, L"---");
			SetDlgItemTextW(window_, 9283, L"---");
			SetDlgItemTextW(window_, 9284, L"0");
			EnableWindow(GetDlgItem(window_, IDC_TEACHER_MANAGE_GRADES_BTN), FALSE);
			return;
		}

		const auto& a = teacherCurrentAssignments_[assignIndex];
		teacherActiveAssignment_ = a;
		std::wstring subjName = LookupSubjectName(db_, a.subjectCode);
		int studentCount = CountStudentsInSection(db_, a.section);

		SetDlgItemTextW(window_, 9261, subjName.c_str());
		SetDlgItemTextW(window_, 9262, a.subjectCode.c_str());
		SetDlgItemTextW(window_, 9281, a.section.c_str());
		SetDlgItemTextW(window_, 9282, a.semester.c_str());
		SetDlgItemTextW(window_, 9283, a.academicYear.c_str());
		SetDlgItemTextW(window_, 9284, std::to_wstring(studentCount).c_str());
		EnableWindow(GetDlgItem(window_, IDC_TEACHER_MANAGE_GRADES_BTN), TRUE);
	}

	void Application::RefreshTeacherDashboard()
	{
		if (!teacherAssignTable_ || !hasCurrentAccount_ || currentAccount_.role != Role::Teacher) return;
		ListView_DeleteAllItems(teacherAssignTable_);

		// Update teacher header badge and bottom-left sidebar user label
		const auto* prof = db_.FindTeacherById(currentAccount_.accountId);
		std::wstring teacherName = prof && !prof->fullName.empty() ? prof->fullName : currentAccount_.username;
		SetDlgItemTextW(window_, 9291, teacherName.c_str());
		std::wstring teacherDept = prof && !prof->department.empty() ? prof->department : L"Instructor";
		SetDlgItemTextW(window_, 9292, teacherDept.c_str());
		SetDlgItemTextW(window_, IDC_DASH_USER_INFO, (teacherName + L" (Teacher)").c_str());

		teacherCurrentAssignments_ = db_.GetTeacherAssignments(currentAccount_.accountId);

		// If no assignments explicitly tied to teacher ID, look up if any assignments exist in store or match default
		if (teacherCurrentAssignments_.empty())
		{
			// Check if any assignments exist in system to display
			auto allTeachers = db_.LoadAllTeachers();
			if (!allTeachers.empty())
			{
				// Link current account if needed
			}
		}

		// Compute metrics across assigned subjects and populate filtered table
		wchar_t queryBuf[128]{};
		if (teacherSearchEdit_) GetWindowTextW(teacherSearchEdit_, queryBuf, 128);
		std::wstring q = ToLower(queryBuf);

		std::set<std::wstring> uniqueStudents;
		std::wstring displaySem = L"1st Sem";
		std::wstring displayAY = L"AY 2025\x2013" L"2026";
		int firstMatchIndex = -1;
		int rowIdx = 0;

		for (size_t i = 0; i < teacherCurrentAssignments_.size(); ++i)
		{
			const auto& a = teacherCurrentAssignments_[i];
			if (i == 0)
			{
				if (!a.semester.empty()) displaySem = a.semester;
				if (!a.academicYear.empty()) displayAY = L"AY " + a.academicYear;
			}

			std::wstring subjName = LookupSubjectName(db_, a.subjectCode);
			std::wstring normAssignSec = NormalizeSection(a.section);
			int studentsCount = 0;
			for (const auto& s : db_.LoadAll())
			{
				if (NormalizeSection(s.section) == normAssignSec)
				{
					studentsCount++;
					uniqueStudents.insert(ToLower(s.studentId));
				}
			}

			if (!q.empty() &&
				ToLower(a.subjectCode).find(q) == std::wstring::npos &&
				ToLower(subjName).find(q) == std::wstring::npos &&
				ToLower(a.section).find(q) == std::wstring::npos)
			{
				continue;
			}

			if (firstMatchIndex < 0) firstMatchIndex = static_cast<int>(i);

			LVITEMW item{}; item.mask = LVIF_TEXT | LVIF_PARAM; item.iItem = rowIdx;
			item.pszText = const_cast<LPWSTR>(a.subjectCode.c_str());
			item.lParam = static_cast<LPARAM>(i);
			ListView_InsertItem(teacherAssignTable_, &item);
			ListView_SetItemText(teacherAssignTable_, rowIdx, 1, const_cast<LPWSTR>(subjName.c_str()));
			ListView_SetItemText(teacherAssignTable_, rowIdx, 2, const_cast<LPWSTR>(a.section.c_str()));
			ListView_SetItemText(teacherAssignTable_, rowIdx, 3, const_cast<LPWSTR>(a.semester.c_str()));

			std::wstring countStr = std::to_wstring(studentsCount);
			ListView_SetItemText(teacherAssignTable_, rowIdx, 4, const_cast<LPWSTR>(countStr.c_str()));
			ListView_SetItemText(teacherAssignTable_, rowIdx, 5, const_cast<LPWSTR>(L"View"));
			rowIdx++;
		}

		// Summary Stat Cards
		SetDlgItemTextW(window_, 9204, std::to_wstring(teacherCurrentAssignments_.size()).c_str());
		SetDlgItemTextW(window_, 9206, std::to_wstring(uniqueStudents.size()).c_str());
		SetDlgItemTextW(window_, 9207, displaySem.c_str());
		SetDlgItemTextW(window_, 9208, displayAY.c_str());

		// Select first visible assignment by default
		if (firstMatchIndex >= 0)
		{
			ListView_SetItemState(teacherAssignTable_, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
			UpdateTeacherDetailPanel(firstMatchIndex);
		}
		else
		{
			UpdateTeacherDetailPanel(-1);
		}
	}

	void Application::RefreshTeacherEnrolledStudents()
	{
		if (!teacherStudentsTable_ || teacherActiveAssignment_.subjectCode.empty()) return;
		ListView_DeleteAllItems(teacherStudentsTable_);
		teacherSelectedStudentId_.clear();

		SetDlgItemTextW(window_, 9621, L"(Click a student from table)");
		SetDlgItemTextW(window_, 9622, L"---");
		SetDlgItemTextW(window_, IDC_TEACHER_STUDENT_PROPOSED_GRADE, L"");
		SetDlgItemTextW(window_, IDC_TEACHER_STUDENT_REASON, L"");
		SetDlgItemTextW(window_, 9628, L"");

		// Fetch all students in the assigned section
		std::wstring assignSectionNorm = NormalizeSection(teacherActiveAssignment_.section);
		auto allStudents = db_.LoadAll();
		std::vector<StudentRecord> sectionStudents;
		for (const auto& s : allStudents)
		{
			if (NormalizeSection(s.section) == assignSectionNorm)
			{
				sectionStudents.push_back(s);
			}
		}

		// Fetch existing requests for this subject
		auto reqs = db_.GetTeacherRequests(currentAccount_.accountId);

		for (size_t i = 0; i < sectionStudents.size(); ++i)
		{
			const auto& st = sectionStudents[i];

			// Look up current grade
			auto grades = db_.GetGrades(st.studentId);
			std::wstring curGrade = L"No Grade";
			for (const auto& g : grades)
			{
				if (ToLower(g.subjectCode) == ToLower(teacherActiveAssignment_.subjectCode))
				{
					wchar_t buf[32]{};
					swprintf_s(buf, L"%.2f", g.grade);
					curGrade = buf;
					break;
				}
			}

			// Look up request status
			std::wstring reqStatus = L"Official";
			for (const auto& r : reqs)
			{
				if (ToLower(r.studentId) == ToLower(st.studentId) &&
					ToLower(r.subjectCode) == ToLower(teacherActiveAssignment_.subjectCode))
				{
					if (r.status == L"Pending")
					{
						reqStatus = L"Pending (" + r.proposedValues + L")";
						break;
					}
					else if (r.status == L"Approved")
					{
						reqStatus = L"Approved";
					}
					else if (r.status == L"Rejected")
					{
						reqStatus = L"Rejected";
					}
				}
			}

			LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = static_cast<int>(i);
			item.pszText = const_cast<LPWSTR>(st.studentId.c_str());
			ListView_InsertItem(teacherStudentsTable_, &item);
			ListView_SetItemText(teacherStudentsTable_, static_cast<int>(i), 1, const_cast<LPWSTR>(st.fullName.c_str()));
			ListView_SetItemText(teacherStudentsTable_, static_cast<int>(i), 2, const_cast<LPWSTR>(st.program.c_str()));
			ListView_SetItemText(teacherStudentsTable_, static_cast<int>(i), 3, const_cast<LPWSTR>(st.section.c_str()));
			ListView_SetItemText(teacherStudentsTable_, static_cast<int>(i), 4, const_cast<LPWSTR>(curGrade.c_str()));
			ListView_SetItemText(teacherStudentsTable_, static_cast<int>(i), 5, const_cast<LPWSTR>(reqStatus.c_str()));
		}
	}

	void Application::HandleTeacherGradeRequestSubmitFromEnrolled()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Teacher) return;
		if (teacherSelectedStudentId_.empty())
		{
			MessageBoxW(window_, L"Please select a student from the table first.", L"Select Student", MB_ICONWARNING);
			return;
		}

		wchar_t propBuf[128]{}, reasonBuf[256]{};
		GetDlgItemTextW(window_, IDC_TEACHER_STUDENT_PROPOSED_GRADE, propBuf, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_STUDENT_REASON, reasonBuf, 256);

		std::wstring proposed = propBuf;
		std::wstring reason = reasonBuf;

		if (proposed.empty() || reason.empty())
		{
			MessageBoxW(window_, L"Please enter both a Proposed Grade and a Reason for the request.", L"Validation Notice", MB_ICONWARNING);
			return;
		}

		// Validate proposed grade format (number 1.0 - 5.0 or INC/DRP)
		try
		{
			double val = std::stod(proposed);
			if (val < 1.0 || val > 5.0)
			{
				MessageBoxW(window_, L"Philippine grading scale is between 1.00 (Highest) and 5.00 (Failed).", L"Grading Scale Warning", MB_ICONWARNING);
				return;
			}
		}
		catch (...)
		{
			if (proposed != L"INC" && proposed != L"DRP" && proposed != L"Inc" && proposed != L"Drp")
			{
				MessageBoxW(window_, L"Please enter a valid numeric grade (e.g. 1.25, 1.50, 1.75, 2.00) or INC/DRP.", L"Invalid Grade", MB_ICONWARNING);
				return;
			}
		}

		// Look up student name
		const auto* st = db_.FindById(teacherSelectedStudentId_);
		std::wstring stName = st ? st->fullName : teacherSelectedStudentId_;

		// Look up current grade
		std::wstring curGrade = L"None";
		for (const auto& g : db_.GetGrades(teacherSelectedStudentId_))
		{
			if (ToLower(g.subjectCode) == ToLower(teacherActiveAssignment_.subjectCode))
			{
				wchar_t b[32]{};
				swprintf_s(b, L"%.2f", g.grade);
				curGrade = b;
				break;
			}
		}

		TeacherRequestRecord req;
		req.teacherId = currentAccount_.accountId;
		req.teacherName = currentAccount_.username;
		req.studentId = teacherSelectedStudentId_;
		req.subjectCode = teacherActiveAssignment_.subjectCode;
		req.requestType = (curGrade == L"None") ? L"New Grade" : L"Grade Change";
		req.originalValues = L"Grade: " + curGrade;
		req.proposedValues = L"Grade: " + proposed;
		req.reason = reason;
		req.status = L"Pending";

		std::wstring err;
		if (!db_.AddTeacherRequest(req, err))
		{
			MessageBoxW(window_, err.c_str(), L"Submission Error", MB_ICONERROR);
			return;
		}

		RecordActivity(currentAccount_, L"Submitted Grade Request", L"Teacher Portal",
			L"Student: " + teacherSelectedStudentId_ + L" (" + stName + L") Subject: " + teacherActiveAssignment_.subjectCode + L" Grade: " + proposed);

		std::wstring successMsg = L"Grade request successfully submitted to Administrator.\n\n"
			L"Student: " + stName + L"\n"
			L"Subject: " + teacherActiveAssignment_.subjectCode + L"\n"
			L"Proposed Grade: " + proposed + L"\n"
			L"Status: PENDING\n\n"
			L"Official records will only update after Admin approval.";

		MessageBoxW(window_, successMsg.c_str(), L"Request Submitted", MB_ICONINFORMATION);

		SetDlgItemTextW(window_, IDC_TEACHER_STUDENT_PROPOSED_GRADE, L"");
		SetDlgItemTextW(window_, IDC_TEACHER_STUDENT_REASON, L"");
		SetDlgItemTextW(window_, 9628, L"Request submitted! Status: PENDING");

		RefreshTeacherEnrolledStudents();
	}

	void Application::RefreshTeacherManagement()
	{
		if (!teacherListTable_ || !hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		ListView_DeleteAllItems(teacherListTable_);

		auto teachers = db_.LoadAllTeachers();
		for (size_t i = 0; i < teachers.size(); ++i)
		{
			const auto& t = teachers[i];
			LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = static_cast<int>(i);
			item.pszText = const_cast<LPWSTR>(t.teacherId.c_str());
			ListView_InsertItem(teacherListTable_, &item);
			ListView_SetItemText(teacherListTable_, static_cast<int>(i), 1, const_cast<LPWSTR>(t.fullName.c_str()));
			ListView_SetItemText(teacherListTable_, static_cast<int>(i), 2, const_cast<LPWSTR>(t.email.c_str()));
			ListView_SetItemText(teacherListTable_, static_cast<int>(i), 3, const_cast<LPWSTR>(t.department.c_str()));
			ListView_SetItemText(teacherListTable_, static_cast<int>(i), 4, const_cast<LPWSTR>(t.status.c_str()));
		}
	}

	void Application::RefreshAdminApproval()
	{
		if (!adminReqTable_ || !hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		ListView_DeleteAllItems(adminReqTable_);

		auto requests = db_.GetTeacherRequests();
		for (size_t i = 0; i < requests.size(); ++i)
		{
			const auto& r = requests[i];
			LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = static_cast<int>(i);
			std::wstring idStr = std::to_wstring(r.requestId);
			item.pszText = const_cast<LPWSTR>(idStr.c_str());
			ListView_InsertItem(adminReqTable_, &item);
			ListView_SetItemText(adminReqTable_, static_cast<int>(i), 1, const_cast<LPWSTR>(r.teacherName.c_str()));
			ListView_SetItemText(adminReqTable_, static_cast<int>(i), 2, const_cast<LPWSTR>(r.studentId.c_str()));
			ListView_SetItemText(adminReqTable_, static_cast<int>(i), 3, const_cast<LPWSTR>(r.requestType.c_str()));
			ListView_SetItemText(adminReqTable_, static_cast<int>(i), 4, const_cast<LPWSTR>(r.proposedValues.c_str()));
			ListView_SetItemText(adminReqTable_, static_cast<int>(i), 5, const_cast<LPWSTR>(r.reason.c_str()));
			ListView_SetItemText(adminReqTable_, static_cast<int>(i), 6, const_cast<LPWSTR>(r.status.c_str()));
			ListView_SetItemText(adminReqTable_, static_cast<int>(i), 7, const_cast<LPWSTR>(r.submittedAt.c_str()));
		}
	}

	void Application::HandleTeacherSave()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || selectedTeacherId_.empty()) return;

		wchar_t empBuf[128]{}, nameBuf[128]{}, userBuf[128]{}, emailBuf[128]{}, phoneBuf[128]{}, deptBuf[128]{}, specBuf[128]{};
		GetDlgItemTextW(window_, IDC_TEACHER_FORM_EMP_ID, empBuf, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_FORM_NAME, nameBuf, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_FORM_USERNAME, userBuf, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_FORM_EMAIL, emailBuf, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_FORM_CONTACT, phoneBuf, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_FORM_DEPT, deptBuf, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_FORM_SPEC, specBuf, 128);

		if (wcslen(nameBuf) == 0 || wcslen(userBuf) == 0 || wcslen(emailBuf) == 0)
		{
			MessageBoxW(window_, L"Full Name, Username, and Email Address are required.", L"Validation Error", MB_ICONWARNING);
			return;
		}

		std::wstring newUsername = userBuf;
		std::wstring newEmail = emailBuf;

		// Duplicate checks across accounts
		for (const auto& a : store_.Accounts())
		{
			if (a.accountId != selectedTeacherId_)
			{
				if (ToLower(a.username) == ToLower(newUsername))
				{
					MessageBoxW(window_, L"That username is already taken by another account.", L"Duplicate Username", MB_ICONWARNING);
					return;
				}
			}
		}

		// Duplicate checks for email in teachers
		for (const auto& t : db_.LoadAllTeachers())
		{
			if (t.teacherId != selectedTeacherId_)
			{
				if (ToLower(t.email) == ToLower(newEmail))
				{
					MessageBoxW(window_, L"That email address is already registered to another teacher.", L"Duplicate Email", MB_ICONWARNING);
					return;
				}
			}
		}

		HWND stCombo = GetDlgItem(window_, IDC_TEACHER_FORM_STATUS);
		int sel = static_cast<int>(SendMessageW(stCombo, CB_GETCURSEL, 0, 0));
		std::wstring status = (sel == 1) ? L"Inactive" : L"Active";

		// Update profile
		TeacherProfileRecord prof;
		prof.teacherId = selectedTeacherId_;
		prof.fullName = nameBuf;
		prof.employeeId = empBuf;
		prof.email = newEmail;
		prof.contactNumber = phoneBuf;
		prof.department = deptBuf;
		prof.specialization = specBuf;
		prof.status = status;

		const auto* oldProf = db_.FindTeacherById(selectedTeacherId_);
		if (oldProf) prof.createdAt = oldProf->createdAt;

		std::wstring err;
		if (!db_.AddOrUpdateTeacher(prof, err))
		{
			MessageBoxW(window_, err.c_str(), L"Error Saving Profile", MB_ICONERROR);
			return;
		}

		// Update Account username and status
		bool accFound = false;
		for (const auto& a : store_.Accounts())
		{
			if (a.accountId == selectedTeacherId_)
			{
				Account updated = a;
				updated.username = newUsername;
				updated.active = (status == L"Active");
				store_.UpdateAccount(updated, err);
				accFound = true;
				break;
			}
		}
		if (!accFound)
		{
			std::wstring salt, hash;
			if (HashPassword(L"Teacher123!", salt, hash, err))
			{
				Account newAcc;
				newAcc.accountId = selectedTeacherId_;
				newAcc.username = newUsername;
				newAcc.passwordSalt = salt;
				newAcc.passwordHash = hash;
				newAcc.role = Role::Teacher;
				newAcc.active = (status == L"Active");
				newAcc.createdUtc = CurrentUtc();
				store_.AddAccount(newAcc, err);
			}
		}

		RecordActivity(currentAccount_, L"Updated Teacher Information", L"Teacher Management", L"Teacher ID: " + selectedTeacherId_ + L" Name: " + prof.fullName);
		MessageBoxW(window_, L"Teacher information updated successfully.", L"Saved", MB_ICONINFORMATION);

		ShowTeacherManagementPage();
	}

	void Application::HandleTeacherPasswordReset()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		int row = ListView_GetNextItem(teacherListTable_, -1, LVNI_SELECTED);
		if (row < 0)
		{
			MessageBoxW(window_, L"Please select a teacher from the table to reset their password.", L"Select Teacher", MB_ICONINFORMATION);
			return;
		}

		wchar_t tId[64]{};
		ListView_GetItemText(teacherListTable_, row, 0, tId, 64);
		std::wstring teacherId = tId;

		const auto* prof = db_.FindTeacherById(teacherId);
		std::wstring teacherName = prof ? prof->fullName : teacherId;

		std::wstring prompt = L"Are you sure you want to reset the password for " + teacherName + L"?\nA temporary secure password will be generated.";
		if (MessageBoxW(window_, prompt.c_str(), L"Confirm Password Reset", MB_YESNO | MB_ICONQUESTION) != IDYES) return;

		std::wstring tempPass = L"Teach@" + std::to_wstring(1000 + (GetTickCount64() % 9000)) + L"!";
		std::wstring salt, hash, err;
		if (HashPassword(tempPass, salt, hash, err))
		{
			bool foundAcc = false;
			for (const auto& a : store_.Accounts())
			{
				if (a.accountId == teacherId)
				{
					Account updated = a;
					updated.passwordSalt = salt;
					updated.passwordHash = hash;
					store_.UpdateAccount(updated, err);
					foundAcc = true;
					break;
				}
			}

			if (!foundAcc)
			{
				Account newAcc;
				newAcc.accountId = teacherId;
				std::wstring u = prof ? prof->email : L"";
				size_t at = u.find(L'@');
				if (at != std::wstring::npos) u = u.substr(0, at);
				if (u.empty()) u = L"teacher_" + teacherId.substr(1, 8);
				newAcc.username = u;
				newAcc.passwordSalt = salt;
				newAcc.passwordHash = hash;
				newAcc.role = Role::Teacher;
				newAcc.active = true;
				newAcc.createdUtc = CurrentUtc();
				store_.AddAccount(newAcc, err);
			}

			RecordActivity(currentAccount_, L"Reset Teacher Password", L"Teacher Management", L"Teacher: " + teacherName);
			std::wstring msg = L"Password successfully reset for " + teacherName + L".\n\nTemporary Password: " + tempPass + L"\n\nPlease provide this securely to the instructor.";
			MessageBoxW(window_, msg.c_str(), L"Password Reset Complete", MB_ICONINFORMATION);
		}
		else
		{
			MessageBoxW(window_, err.c_str(), L"Error Generating Password", MB_ICONERROR);
		}
	}

	void Application::HandleTeacherRequestSubmit()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Teacher) return;

		wchar_t bufStudent[128]{}, bufSubj[128]{}, bufProp[256]{}, bufReason[512]{};
		GetDlgItemTextW(window_, IDC_TEACHER_REQ_STUDENT, bufStudent, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_REQ_SUBJECT, bufSubj, 128);
		GetDlgItemTextW(window_, IDC_TEACHER_REQ_PROP_VAL, bufProp, 256);
		GetDlgItemTextW(window_, IDC_TEACHER_REQ_REASON, bufReason, 512);

		HWND cType = GetDlgItem(window_, IDC_TEACHER_REQ_TYPE);
		int sel = static_cast<int>(SendMessageW(cType, CB_GETCURSEL, 0, 0));
		std::wstring type = sel == 1 ? L"Attendance Correction" : sel == 2 ? L"Student Info Correction" : L"Grade Change";

		TeacherRequestRecord req;
		req.teacherId = currentAccount_.accountId;
		req.teacherName = currentAccount_.username;
		req.studentId = bufStudent;
		req.subjectCode = bufSubj;
		req.requestType = type;
		req.proposedValues = bufProp;
		req.reason = bufReason;
		req.status = L"Pending";

		std::wstring err;
		if (!db_.AddTeacherRequest(req, err))
		{
			MessageBoxW(window_, err.c_str(), L"Submission Error", MB_ICONWARNING);
			return;
		}

		RecordActivity(currentAccount_, L"Submitted Edit Request", L"Teacher Requests", L"Student ID: " + req.studentId);
		MessageBoxW(window_, L"Request submitted successfully with status PENDING.", L"Success", MB_ICONINFORMATION);

		SetDlgItemTextW(window_, IDC_TEACHER_REQ_STUDENT, L"");
		SetDlgItemTextW(window_, IDC_TEACHER_REQ_SUBJECT, L"");
		SetDlgItemTextW(window_, IDC_TEACHER_REQ_PROP_VAL, L"");
		SetDlgItemTextW(window_, IDC_TEACHER_REQ_REASON, L"");
		RefreshTeacherDashboard();
	}

	void Application::HandleAdminRequestDecision(bool approve)
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		int row = ListView_GetNextItem(adminReqTable_, -1, LVNI_SELECTED);
		if (row < 0)
		{
			MessageBoxW(window_, L"Please select a request from the table.", L"Select Request", MB_ICONINFORMATION);
			return;
		}

		wchar_t idBuf[64]{};
		ListView_GetItemText(adminReqTable_, row, 0, idBuf, 64);
		int64_t reqId = _wtoi(idBuf);

		wchar_t remarksBuf[256]{};
		GetDlgItemTextW(window_, IDC_ADMIN_REQ_REMARKS, remarksBuf, 256);

		std::wstring prompt = approve ? L"Are you sure you want to APPROVE this request and update official records?" : L"Are you sure you want to REJECT this request?";
		if (MessageBoxW(window_, prompt.c_str(), L"Confirm Decision", MB_YESNO | MB_ICONQUESTION) != IDYES) return;

		std::wstring err;
		if (!db_.ReviewTeacherRequest(reqId, approve, currentAccount_.username, remarksBuf, err))
		{
			MessageBoxW(window_, err.c_str(), L"Review Error", MB_ICONERROR);
			return;
		}

		RecordActivity(currentAccount_, approve ? L"Approved Teacher Request" : L"Rejected Teacher Request", L"Approval Workflow", L"Req ID: " + std::to_wstring(reqId));
		MessageBoxW(window_, approve ? L"Request Approved and official records updated." : L"Request Rejected.", L"Decision Recorded", MB_ICONINFORMATION);

		SetDlgItemTextW(window_, IDC_ADMIN_REQ_REMARKS, L"");
		RefreshAdminApproval();
	}
}
