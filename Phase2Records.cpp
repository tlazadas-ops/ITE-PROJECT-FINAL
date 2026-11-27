#include "Phase1App.h"

#include <commdlg.h>
#include <gdiplus.h>
#include <algorithm>
#include <cwctype>

#pragma comment(lib, "comdlg32.lib")

using namespace Gdiplus;

namespace dfcamclp
{
	namespace
	{
		constexpr int FormLabelBase = 9200;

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
			HWND control = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, x, y, width, 220, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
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
			// Trim leading/trailing whitespace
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
	}

	void Application::BuildStudentRecordsPage(HWND parent)
	{
		PhaseLabel(window_, parent, 1502, L"Student Records", 260, 30, 500, 38, titleFont_);
		PhaseLabel(window_, parent, 1503, L"Manage student information, enrollment details and academic status.", 260, 72, 650, 24, regularFont_);
		PhaseButton(window_, parent, IDC_RECORDS_ADD, L"+ Add Student", 1020, 30, 160, 38, mediumFont_);

		// Search and filter toolbar
		HWND search = PhaseEdit(window_, parent, IDC_RECORDS_SEARCH, 260, 112, 250, 32, regularFont_);
		SendMessageW(search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Search ID, name..."));

		PhaseCombo(window_, parent, IDC_RECORDS_PROGRAM_FILTER, 520, 112, 140, regularFont_, { L"All Courses", L"BSIS", L"BSIT", L"BSCS", L"BA", L"HRM", L"ENGINEERING", L"EDUC", L"CRIMINOLOGY", L"NURSING", L"FA" });
		PhaseCombo(window_, parent, IDC_RECORDS_YEAR_FILTER, 670, 112, 120, regularFont_, { L"All Years", L"1st Year", L"2nd Year", L"3rd Year", L"4th Year" });
		PhaseCombo(window_, parent, IDC_RECORDS_STATUS_FILTER, 800, 112, 130, regularFont_, { L"All Status", L"Regular", L"Irregular", L"Transferee", L"Graduated", L"Inactive" });
		PhaseButton(window_, parent, IDC_RECORDS_CLEAR_FILTERS, L"Clear Filters", 940, 112, 105, 32, regularFont_);

		// Student records listview
		recordsTable_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, 260, 160, 920, 440, window_, reinterpret_cast<HMENU>(IDC_RECORDS_TABLE), GetModuleHandleW(nullptr), nullptr);
		AssignPage(recordsTable_, parent);
		SendMessageW(recordsTable_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		ListView_SetExtendedListViewStyle(recordsTable_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

		const wchar_t* columns[] = { L"Student ID", L"Student Name", L"Course", L"Year Level", L"Section", L"Email Address", L"Status", L"Enrollment" };
		const int widths[] = { 115, 185, 85, 85, 75, 195, 90, 90 };
		for (int i = 0; i < 8; ++i)
		{
			LVCOLUMNW column{};
			column.mask = LVCF_TEXT | LVCF_WIDTH;
			column.cx = widths[i];
			column.pszText = const_cast<LPWSTR>(columns[i]);
			ListView_InsertColumn(recordsTable_, i, &column);
		}

		// Empty state label
		recordsEmptyLabel_ = CreateWindowExW(0, L"STATIC", L"No student records found.", WS_CHILD | SS_CENTER, 360, 350, 720, 30, window_, reinterpret_cast<HMENU>(IDC_RECORDS_EMPTY_LABEL), GetModuleHandleW(nullptr), nullptr);
		AssignPage(recordsEmptyLabel_, parent);
		SendMessageW(recordsEmptyLabel_, WM_SETFONT, reinterpret_cast<WPARAM>(mediumFont_), TRUE);

		// Record count label
		recordsCountLabel_ = PhaseLabel(window_, parent, IDC_RECORDS_COUNT_LABEL, L"", 260, 616, 400, 24, regularFont_);

		// Bottom action buttons
		PhaseButton(window_, parent, IDC_RECORDS_EDIT, L"Edit Student", 895, 612, 130, 36, regularFont_);
		PhaseButton(window_, parent, IDC_RECORDS_DELETE, L"Delete Student", 1035, 612, 145, 36, regularFont_);

		PhaseLabel(window_, parent, 1504, L"Select a row to edit or delete. Double-click any row to quickly edit details.", 260, 650, 700, 22, regularFont_);
	}

	void Application::BuildStudentFormPage(HWND parent)
	{
		PhaseLabel(window_, parent, IDC_FORM_TITLE, L"Add New Student", 260, 30, 500, 38, titleFont_);
		PhaseLabel(window_, parent, IDC_FORM_SUBTITLE, L"Enter student personal information and academic enrollment details.", 260, 72, 600, 24, regularFont_);
		PhaseButton(window_, parent, IDC_FORM_SAVE, L"Save Student", 910, 30, 140, 38, mediumFont_);
		PhaseButton(window_, parent, IDC_FORM_BACK, L"Cancel", 1060, 30, 120, 38, regularFont_);

		// Left Card: Personal Information (x = 275)
		PhaseLabel(window_, parent, FormLabelBase + 100, L"Personal Information", 275, 115, 380, 24, headerFont_);

		PhaseLabel(window_, parent, FormLabelBase + 1, L"Student ID *", 275, 145, 200, 18, regularFont_);
		HWND idEdit = PhaseEdit(window_, parent, IDC_FORM_STUDENT_ID, 275, 165, 280, 30, regularFont_);
		SendMessageW(idEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. 2026-0001"));
		PhaseButton(window_, parent, IDC_FORM_GEN_ID, L"Auto-Generate", 565, 165, 110, 30, regularFont_);

		PhaseLabel(window_, parent, FormLabelBase + 2, L"First Name *", 275, 202, 200, 18, regularFont_);
		PhaseEdit(window_, parent, IDC_FORM_FIRST_NAME, 275, 222, 400, 30, regularFont_);

		PhaseLabel(window_, parent, FormLabelBase + 3, L"Middle Name (Optional)", 275, 259, 200, 18, regularFont_);
		PhaseEdit(window_, parent, IDC_FORM_MIDDLE_NAME, 275, 279, 400, 30, regularFont_);

		PhaseLabel(window_, parent, FormLabelBase + 4, L"Last Name *", 275, 316, 200, 18, regularFont_);
		PhaseEdit(window_, parent, IDC_FORM_LAST_NAME, 275, 336, 400, 30, regularFont_);

		PhaseLabel(window_, parent, FormLabelBase + 5, L"Gender *", 275, 373, 190, 18, regularFont_);
		PhaseCombo(window_, parent, IDC_FORM_GENDER, 275, 393, 190, regularFont_, { L"Select Gender", L"Male", L"Female", L"Other" });

		PhaseLabel(window_, parent, FormLabelBase + 6, L"Date of Birth (YYYY-MM-DD) *", 480, 373, 195, 18, regularFont_);
		HWND dobEdit = PhaseEdit(window_, parent, IDC_FORM_DOB, 480, 393, 195, 30, regularFont_);
		SendMessageW(dobEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"YYYY-MM-DD"));

		PhaseLabel(window_, parent, FormLabelBase + 7, L"Email Address *", 275, 430, 200, 18, regularFont_);
		HWND emailEdit = PhaseEdit(window_, parent, IDC_FORM_EMAIL, 275, 450, 400, 30, regularFont_);
		SendMessageW(emailEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"student@dfcamclp.edu.ph"));

		PhaseLabel(window_, parent, FormLabelBase + 8, L"Contact Number *", 275, 487, 200, 18, regularFont_);
		HWND contactEdit = PhaseEdit(window_, parent, IDC_FORM_CONTACT, 275, 507, 400, 30, regularFont_);
		SendMessageW(contactEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"09123456789"));

		PhaseLabel(window_, parent, FormLabelBase + 9, L"Complete Address *", 275, 544, 200, 18, regularFont_);
		PhaseEdit(window_, parent, IDC_FORM_ADDRESS, 275, 564, 400, 30, regularFont_);

		// Right Card: Academic & Profile Information (x = 725)
		PhaseLabel(window_, parent, FormLabelBase + 200, L"Academic & Profile Information", 725, 115, 400, 24, headerFont_);

		PhaseLabel(window_, parent, FormLabelBase + 10, L"Course / Program *", 725, 145, 200, 18, regularFont_);
		PhaseCombo(window_, parent, IDC_FORM_PROGRAM, 725, 165, 430, regularFont_, { L"Select Program", L"BSIS", L"BSIT", L"BSCS", L"BA", L"HRM", L"ENGINEERING", L"EDUC", L"CRIMINOLOGY", L"NURSING", L"FA" });

		PhaseLabel(window_, parent, FormLabelBase + 11, L"Year Level *", 725, 202, 205, 18, regularFont_);
		PhaseCombo(window_, parent, IDC_FORM_YEAR, 725, 222, 205, regularFont_, { L"Select Year Level", L"1st Year", L"2nd Year", L"3rd Year", L"4th Year" });

		PhaseLabel(window_, parent, FormLabelBase + 12, L"Section *", 945, 202, 210, 18, regularFont_);
		HWND secEdit = PhaseEdit(window_, parent, IDC_FORM_SECTION, 945, 222, 210, 30, regularFont_);
		SendMessageW(secEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"e.g. BSIS-3A"));

		PhaseLabel(window_, parent, FormLabelBase + 13, L"Academic Status *", 725, 259, 205, 18, regularFont_);
		PhaseCombo(window_, parent, IDC_FORM_STATUS, 725, 279, 205, regularFont_, { L"Select Status", L"Regular", L"Irregular", L"Transferee", L"Graduated", L"Inactive" });

		PhaseLabel(window_, parent, FormLabelBase + 14, L"Enrollment Date (YYYY-MM-DD) *", 945, 259, 210, 18, regularFont_);
		HWND enrEdit = PhaseEdit(window_, parent, IDC_FORM_ENROLLMENT, 945, 279, 210, 30, regularFont_);
		SendMessageW(enrEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"YYYY-MM-DD"));

		PhaseLabel(window_, parent, FormLabelBase + 15, L"Profile Picture (JPG, JPEG, PNG)", 725, 325, 350, 18, regularFont_);
		HWND picBox = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_BITMAP | SS_CENTERIMAGE | WS_BORDER, 725, 348, 100, 100, window_, reinterpret_cast<HMENU>(IDC_FORM_PICTURE), GetModuleHandleW(nullptr), nullptr);
		AssignPage(picBox, parent);

		PhaseButton(window_, parent, IDC_FORM_BROWSE, L"Choose Picture", 840, 355, 140, 34, regularFont_);
		PhaseButton(window_, parent, IDC_FORM_REMOVE, L"Remove", 840, 398, 140, 34, regularFont_);
		PhaseLabel(window_, parent, IDC_FORM_PICTURE_NAME, L"No picture selected", 840, 440, 315, 20, regularFont_);

		// Message Banner
		PhaseLabel(window_, parent, IDC_FORM_MESSAGE, L"", 725, 485, 430, 45, regularFont_);

		// Bottom Save and Cancel buttons
		PhaseButton(window_, parent, IDC_FORM_SAVE_BOTTOM, L"Save Student", 725, 555, 210, 38, mediumFont_);
		PhaseButton(window_, parent, IDC_FORM_CANCEL_BOTTOM, L"Cancel", 950, 555, 205, 38, regularFont_);
	}

	void Application::ShowStudentRecordsPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_, L"Access denied. Administrator privileges are required to view Student Records.", L"Access Control", MB_ICONWARNING);
			return;
		}
		ShowPage(pageRecords_);
		RefreshStudentTable();
	}

	void Application::RefreshStudentTable()
	{
		if (!recordsTable_) return;
		ListView_DeleteAllItems(recordsTable_);

		std::wstring search = ControlText(window_, IDC_RECORDS_SEARCH);
		std::wstring program = SelectedComboText(window_, IDC_RECORDS_PROGRAM_FILTER);
		std::wstring yearLevel = SelectedComboText(window_, IDC_RECORDS_YEAR_FILTER);
		std::wstring status = SelectedComboText(window_, IDC_RECORDS_STATUS_FILTER);

		auto filtered = db_.Search(search, program, yearLevel, status);
		if (filtered.empty() && search.empty() && program.empty() && yearLevel.empty() && status.empty())
		{
			filtered = store_.FilterStudents(search, program, yearLevel, status);
		}
		auto allStudents = db_.LoadAll();
		if (allStudents.empty()) allStudents = store_.Students();

		for (int row = 0; row < static_cast<int>(filtered.size()); ++row)
		{
			const auto& s = filtered[row];
			std::wstring name = s.fullName.empty() ? (s.firstName + L" " + s.lastName) : s.fullName;

			LVITEMW item{};
			item.mask = LVIF_TEXT;
			item.iItem = row;
			item.iSubItem = 0;
			item.pszText = const_cast<LPWSTR>(s.studentId.c_str());
			ListView_InsertItem(recordsTable_, &item);

			ListView_SetItemText(recordsTable_, row, 1, const_cast<LPWSTR>(name.c_str()));
			ListView_SetItemText(recordsTable_, row, 2, const_cast<LPWSTR>(s.program.c_str()));
			ListView_SetItemText(recordsTable_, row, 3, const_cast<LPWSTR>(s.yearLevel.c_str()));
			ListView_SetItemText(recordsTable_, row, 4, const_cast<LPWSTR>(s.section.c_str()));
			ListView_SetItemText(recordsTable_, row, 5, const_cast<LPWSTR>(s.email.c_str()));
			ListView_SetItemText(recordsTable_, row, 6, const_cast<LPWSTR>(s.academicStatus.c_str()));
			ListView_SetItemText(recordsTable_, row, 7, const_cast<LPWSTR>(s.enrollmentDate.c_str()));
		}

		// Count label
		wchar_t countBuf[128]{};
		swprintf_s(countBuf, L"Showing %zu of %zu student records", filtered.size(), allStudents.size());
		if (recordsCountLabel_) SetWindowTextW(recordsCountLabel_, countBuf);

		// Empty state label
		if (recordsEmptyLabel_)
		{
			if (filtered.empty())
			{
				if (allStudents.empty())
					SetWindowTextW(recordsEmptyLabel_, L"No student records in the system. Click '+ Add Student' above to register the first student.");
				else
					SetWindowTextW(recordsEmptyLabel_, L"No students match the current search / filter criteria.");
				ShowWindow(recordsEmptyLabel_, SW_SHOW);
				BringWindowToTop(recordsEmptyLabel_);
			}
			else
			{
				ShowWindow(recordsEmptyLabel_, SW_HIDE);
			}
		}
	}

	void Application::ClearStudentForm()
	{
		const int edits[] = { IDC_FORM_STUDENT_ID, IDC_FORM_FIRST_NAME, IDC_FORM_MIDDLE_NAME, IDC_FORM_LAST_NAME, IDC_FORM_DOB, IDC_FORM_EMAIL, IDC_FORM_CONTACT, IDC_FORM_ADDRESS, IDC_FORM_SECTION, IDC_FORM_ENROLLMENT };
		for (int id : edits) SetWindowTextW(GetDlgItem(window_, id), L"");

		const int combos[] = { IDC_FORM_GENDER, IDC_FORM_PROGRAM, IDC_FORM_YEAR, IDC_FORM_STATUS };
		for (int id : combos) SendMessageW(GetDlgItem(window_, id), CB_SETCURSEL, 0, 0);

		ClearStudentPicture();
		SetFormMessage(L"", false);

		// Enable student ID edit and auto-generate button
		EnableWindow(GetDlgItem(window_, IDC_FORM_STUDENT_ID), TRUE);
		EnableWindow(GetDlgItem(window_, IDC_FORM_GEN_ID), TRUE);
	}

	void Application::PopulateStudentForm(const StudentRecord& student)
	{
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_STUDENT_ID), student.studentId.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_FIRST_NAME), student.firstName.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_MIDDLE_NAME), student.middleName.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_LAST_NAME), student.lastName.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_DOB), student.dateOfBirth.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_EMAIL), student.email.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_CONTACT), student.contactNumber.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_ADDRESS), student.address.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_SECTION), student.section.c_str());
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_ENROLLMENT), student.enrollmentDate.c_str());

		const int ids[] = { IDC_FORM_GENDER, IDC_FORM_PROGRAM, IDC_FORM_YEAR, IDC_FORM_STATUS };
		const std::wstring values[] = { student.gender, student.program, student.yearLevel, student.academicStatus };
		for (int i = 0; i < 4; ++i)
		{
			HWND combo = GetDlgItem(window_, ids[i]);
			int count = static_cast<int>(SendMessageW(combo, CB_GETCOUNT, 0, 0));
			for (int j = 0; j < count; ++j)
			{
				wchar_t text[128]{};
				SendMessageW(combo, CB_GETLBTEXT, j, reinterpret_cast<LPARAM>(text));
				if (values[i] == text)
				{
					SendMessageW(combo, CB_SETCURSEL, j, 0);
					break;
				}
			}
		}

		// Disable auto-generate in edit mode
		EnableWindow(GetDlgItem(window_, IDC_FORM_GEN_ID), FALSE);

		// Profile Picture
		formPicturePath_ = student.profilePicturePath;
		if (!formPicturePath_.empty() && GetFileAttributesW(formPicturePath_.c_str()) != INVALID_FILE_ATTRIBUTES)
		{
			Bitmap* loaded = Bitmap::FromFile(formPicturePath_.c_str());
			if (loaded && loaded->GetLastStatus() == Ok)
			{
				HWND preview = GetDlgItem(window_, IDC_FORM_PICTURE);
				RECT rc{ 0, 0, 100, 100 };
				if (preview) GetClientRect(preview, &rc);
				int w = (std::max)(1L, rc.right), h = (std::max)(1L, rc.bottom);
				Bitmap scaled(w, h, PixelFormat32bppARGB);
				Graphics g(&scaled);
				g.Clear(Color(245, 247, 251));
				g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
				g.SetSmoothingMode(SmoothingModeAntiAlias);

				UINT imgW = loaded->GetWidth(), imgH = loaded->GetHeight();
				if (imgW > 0 && imgH > 0)
				{
					float scale = (std::min)(static_cast<float>(w) / imgW, static_cast<float>(h) / imgH);
					float dw = imgW * scale, dh = imgH * scale;
					g.DrawImage(loaded, (w - dw) / 2.0f, (h - dh) / 2.0f, dw, dh);
				}
				delete loaded;

				if (formPictureBitmap_) { DeleteObject(formPictureBitmap_); formPictureBitmap_ = nullptr; }
				scaled.GetHBITMAP(Color(245, 247, 251), &formPictureBitmap_);
				if (preview) SendMessageW(preview, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(formPictureBitmap_));
				const wchar_t* fileName = wcsrchr(formPicturePath_.c_str(), L'\\');
				SetDlgItemTextW(window_, IDC_FORM_PICTURE_NAME, fileName ? (fileName + 1) : formPicturePath_.c_str());
			}
			else
			{
				delete loaded;
				SetDlgItemTextW(window_, IDC_FORM_PICTURE_NAME, L"Picture file not found");
			}
		}
		else
		{
			SetDlgItemTextW(window_, IDC_FORM_PICTURE_NAME, L"No picture selected");
		}
	}

	void Application::ShowStudentForm(const StudentRecord* student)
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_, L"Access denied. Administrator privileges are required.", L"Access Control", MB_ICONWARNING);
			return;
		}
		formIsEdit_ = (student != nullptr);
		editingStudentId_ = student ? student->studentId : L"";
		if (student)
		{
			// Ensure the selected legacy/store-only record is represented in both existing stores
			// before the shared edit-and-save path runs. This is an additive synchronization.
			std::wstring syncError;
			if (!db_.Exists(student->studentId) && !db_.InsertOrReplace(*student, syncError))
			{
				MessageBoxW(window_, syncError.c_str(), L"Student Record", MB_ICONERROR);
				return;
			}
			if (!store_.FindStudent(student->studentId))
			{
				if (!store_.AddStudent(*student, syncError) || !store_.Save(syncError))
				{
					MessageBoxW(window_, syncError.c_str(), L"Student Record", MB_ICONERROR);
					return;
				}
			}
		}
		ShowPage(pageStudentForm_);
		ClearStudentForm();

		if (student)
		{
			SetWindowTextW(GetDlgItem(window_, IDC_FORM_TITLE), (L"Edit Student: " + student->studentId).c_str());
			SetWindowTextW(GetDlgItem(window_, IDC_FORM_SUBTITLE), L"Update student academic details and personal information.");
			PopulateStudentForm(*student);
		}
		else
		{
			SetWindowTextW(GetDlgItem(window_, IDC_FORM_TITLE), L"Add New Student");
			SetWindowTextW(GetDlgItem(window_, IDC_FORM_SUBTITLE), L"Register a new student in the DFCAMCLP academic records system.");
			// Pre-fill enrollment date with today's date
			SetWindowTextW(GetDlgItem(window_, IDC_FORM_ENROLLMENT), CurrentDateIso().c_str());
			// Suggest next student ID
			AutoGenerateStudentId();
		}
		SetFocus(GetDlgItem(window_, IDC_FORM_FIRST_NAME));
	}

	bool Application::ReadStudentForm(StudentRecord& student, std::wstring& error) const
	{
		student.studentId = ControlText(window_, IDC_FORM_STUDENT_ID);
		student.firstName = ControlText(window_, IDC_FORM_FIRST_NAME);
		student.middleName = ControlText(window_, IDC_FORM_MIDDLE_NAME);
		student.lastName = ControlText(window_, IDC_FORM_LAST_NAME);
		student.gender = SelectedComboText(window_, IDC_FORM_GENDER);
		student.dateOfBirth = ControlText(window_, IDC_FORM_DOB);
		student.email = ControlText(window_, IDC_FORM_EMAIL);
		student.contactNumber = ControlText(window_, IDC_FORM_CONTACT);
		student.address = ControlText(window_, IDC_FORM_ADDRESS);
		student.program = SelectedComboText(window_, IDC_FORM_PROGRAM);
		student.yearLevel = SelectedComboText(window_, IDC_FORM_YEAR);
		student.section = ControlText(window_, IDC_FORM_SECTION);
		student.academicStatus = SelectedComboText(window_, IDC_FORM_STATUS);
		student.enrollmentDate = ControlText(window_, IDC_FORM_ENROLLMENT);
		student.profilePicturePath = formPicturePath_;

		student.fullName = student.firstName + (student.middleName.empty() ? L"" : (L" " + student.middleName)) + L" " + student.lastName;

		if (student.studentId.empty()) { error = L"Student ID is required."; return false; }
		if (student.firstName.empty()) { error = L"First Name is required."; return false; }
		if (student.lastName.empty()) { error = L"Last Name is required."; return false; }
		if (student.gender.empty()) { error = L"Please select a Gender."; return false; }
		if (student.dateOfBirth.empty()) { error = L"Date of Birth is required."; return false; }
		if (!IsValidDate(student.dateOfBirth)) { error = L"Enter Date of Birth in YYYY-MM-DD format (e.g. 2004-05-15)."; return false; }
		if (student.email.empty()) { error = L"Email Address is required."; return false; }
		if (!IsValidEmail(student.email)) { error = L"Enter a valid email address (e.g. student@dfcamclp.edu.ph)."; return false; }
		if (student.contactNumber.empty()) { error = L"Contact Number is required."; return false; }
		if (student.address.empty()) { error = L"Complete Address is required."; return false; }
		if (student.program.empty()) { error = L"Please select a Course / Program."; return false; }
		if (student.yearLevel.empty()) { error = L"Please select a Year Level."; return false; }
		if (student.section.empty()) { error = L"Section is required (e.g. BSIS-3A)."; return false; }
		if (student.academicStatus.empty()) { error = L"Please select an Academic Status."; return false; }
		if (student.enrollmentDate.empty()) { error = L"Enrollment Date is required."; return false; }
		if (!IsValidDate(student.enrollmentDate)) { error = L"Enter Enrollment Date in YYYY-MM-DD format (e.g. 2026-08-20)."; return false; }

		// Unique Student ID check
		if (!formIsEdit_ && (db_.Exists(student.studentId) || store_.FindStudent(student.studentId)))
		{
			error = L"Student ID already exists in the system. Please use a unique Student ID.";
			return false;
		}
		if (formIsEdit_ && ToLower(student.studentId) != ToLower(editingStudentId_) && (db_.Exists(student.studentId) || store_.FindStudent(student.studentId)))
		{
			error = L"Student ID already belongs to another registered student.";
			return false;
		}

		return true;
	}

	void Application::AutoGenerateStudentId()
	{
		std::wstring nextId = store_.GenerateNextStudentId();
		SetWindowTextW(GetDlgItem(window_, IDC_FORM_STUDENT_ID), nextId.c_str());
	}

	void Application::ChooseStudentPicture()
	{
		OPENFILENAMEW dialog{ sizeof(dialog) };
		wchar_t path[MAX_PATH]{};
		dialog.hwndOwner = window_;
		dialog.lpstrFilter = L"Image Files (*.jpg;*.jpeg;*.png)\0*.jpg;*.jpeg;*.png\0All Files (*.*)\0*.*\0";
		dialog.lpstrFile = path;
		dialog.nMaxFile = MAX_PATH;
		dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

		if (!GetOpenFileNameW(&dialog)) return;

		Bitmap* loaded = Bitmap::FromFile(path);
		if (!loaded || loaded->GetLastStatus() != Ok)
		{
			delete loaded;
			SetFormMessage(L"The selected picture could not be loaded or is corrupted.", true);
			return;
		}

		ClearStudentPicture();
		formPicturePath_ = path;

		HWND preview = GetDlgItem(window_, IDC_FORM_PICTURE);
		RECT rc{ 0, 0, 100, 100 };
		if (preview) GetClientRect(preview, &rc);
		int w = (std::max)(1L, rc.right), h = (std::max)(1L, rc.bottom);
		Bitmap scaled(w, h, PixelFormat32bppARGB);
		Graphics g(&scaled);
		g.Clear(Color(245, 247, 251));
		g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
		g.SetSmoothingMode(SmoothingModeAntiAlias);

		UINT imgW = loaded->GetWidth(), imgH = loaded->GetHeight();
		if (imgW > 0 && imgH > 0)
		{
			float scale = (std::min)(static_cast<float>(w) / imgW, static_cast<float>(h) / imgH);
			float dw = imgW * scale, dh = imgH * scale;
			g.DrawImage(loaded, (w - dw) / 2.0f, (h - dh) / 2.0f, dw, dh);
		}
		delete loaded;

		scaled.GetHBITMAP(Color(245, 247, 251), &formPictureBitmap_);
		if (preview) SendMessageW(preview, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(formPictureBitmap_));

		const wchar_t* fileName = wcsrchr(path, L'\\');
		SetDlgItemTextW(window_, IDC_FORM_PICTURE_NAME, fileName ? (fileName + 1) : path);
		SetFormMessage(L"Picture selected successfully.", false);
	}

	void Application::ClearStudentPicture()
	{
		HWND preview = GetDlgItem(window_, IDC_FORM_PICTURE);
		if (preview) SendMessageW(preview, STM_SETIMAGE, IMAGE_BITMAP, 0);
		if (formPictureBitmap_)
		{
			DeleteObject(formPictureBitmap_);
			formPictureBitmap_ = nullptr;
		}
		delete formPictureImage_;
		formPictureImage_ = nullptr;
		formPicturePath_.clear();
		SetDlgItemTextW(window_, IDC_FORM_PICTURE_NAME, L"No picture selected");
	}

	void Application::SetFormMessage(const std::wstring& message, bool error)
	{
		HWND msgCtrl = GetDlgItem(window_, IDC_FORM_MESSAGE);
		if (!msgCtrl) return;
		SetPropW(msgCtrl, L"DFCAMCLP_IS_ERROR", reinterpret_cast<HANDLE>(static_cast<INT_PTR>(error ? 1 : 0)));
		SetWindowTextW(msgCtrl, message.c_str());
		InvalidateRect(msgCtrl, nullptr, TRUE);
	}
}
