// DFCAMCLP - Phase 11: Read-only administrator activity log
#include "Phase1App.h"

#include <commctrl.h>
#include <string>
#include <vector>

namespace dfcamclp
{
	namespace
	{
		void AL_SetPage(HWND control, HWND page) { SetPropW(control, L"DFCAMCLP_PAGE", page); }
		HWND AL_Label(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h, owner,
				reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AL_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND AL_Edit(HWND owner, HWND page, int id, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
				x, y, w, h, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AL_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND AL_Button(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, y, w, h,
				owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AL_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND AL_Combo(HWND owner, HWND page, int id, int x, int y, int w, HFONT font, const std::vector<std::wstring>& values)
		{
			HWND c = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
				x, y, w, 200, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AL_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			for (const auto& value : values) SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value.c_str()));
			SendMessageW(c, CB_SETCURSEL, 0, 0); return c;
		}
		HWND AL_Table(HWND owner, HWND page, int id, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
				x, y, w, h, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			AL_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			ListView_SetExtendedListViewStyle(c, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
			const wchar_t* headings[] = { L"Log ID", L"Account", L"Role", L"Activity", L"Module", L"Date / Time" };
			const int widths[] = { 72, 155, 80, 220, 120, 175 };
			for (int i = 0; i < 6; ++i)
			{
				LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH; col.pszText = const_cast<LPWSTR>(headings[i]); col.cx = widths[i];
				ListView_InsertColumn(c, i, &col);
			}
			return c;
		}
		std::wstring AL_ControlText(HWND owner, int id)
		{
			HWND c = GetDlgItem(owner, id); if (!c) return {};
			int n = GetWindowTextLengthW(c); std::wstring value(static_cast<size_t>(n) + 1, L'\0');
			GetWindowTextW(c, value.data(), n + 1); value.resize(n); return value;
		}
		std::wstring AL_ComboText(HWND owner, int id)
		{
			HWND c = GetDlgItem(owner, id); if (!c) return {};
			int i = static_cast<int>(SendMessageW(c, CB_GETCURSEL, 0, 0)); if (i < 0) return {};
			int n = static_cast<int>(SendMessageW(c, CB_GETLBTEXTLEN, i, 0));
			std::wstring value(static_cast<size_t>(n) + 1, L'\0'); SendMessageW(c, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(value.data())); value.resize(n);
			return value == L"All" ? L"" : value;
		}
	}

	void Application::BuildActivityLogsPage(HWND parent)
	{
		AL_Label(window_, parent, 11021, L"Activity Logs", 255, 25, 700, 38, titleFont_);
		AL_Label(window_, parent, 11022, L"Search account", 260, 68, 170, 18, regularFont_);
		activityUserSearch_ = AL_Edit(window_, parent, IDC_ACTIVITY_USER_SEARCH, 260, 88, 215, 30, regularFont_);
		AL_Label(window_, parent, 11023, L"Search activity", 485, 68, 180, 18, regularFont_);
		activityActionSearch_ = AL_Edit(window_, parent, IDC_ACTIVITY_ACTION_SEARCH, 485, 88, 240, 30, regularFont_);
		AL_Label(window_, parent, 11024, L"Role", 735, 68, 80, 18, regularFont_);
		activityRoleFilter_ = AL_Combo(window_, parent, IDC_ACTIVITY_ROLE_FILTER, 735, 88, 105, regularFont_, { L"All", L"Admin", L"Registrar", L"Teacher", L"Student" });
		AL_Label(window_, parent, 11025, L"Module", 850, 68, 120, 18, regularFont_);
		activityModuleFilter_ = AL_Combo(window_, parent, IDC_ACTIVITY_MODULE_FILTER, 850, 88, 145, regularFont_,
			{ L"All", L"Account", L"Student Records", L"Grades", L"Attendance", L"Digital Student ID", L"Portfolio", L"Teacher Management", L"Teacher Portal", L"Approval Requests", L"Document Requests", L"Lost & Found" });
		AL_Label(window_, parent, 11026, L"Sort", 1005, 68, 70, 18, regularFont_);
		activitySort_ = AL_Combo(window_, parent, IDC_ACTIVITY_SORT, 1005, 88, 145, regularFont_, { L"Newest first", L"Oldest first" });
		AL_Label(window_, parent, 11027, L"From (YYYY-MM-DD)", 260, 128, 180, 18, regularFont_);
		activityDateFrom_ = AL_Edit(window_, parent, IDC_ACTIVITY_DATE_FROM, 260, 148, 145, 30, regularFont_);
		AL_Label(window_, parent, 11028, L"To (YYYY-MM-DD)", 415, 128, 180, 18, regularFont_);
		activityDateTo_ = AL_Edit(window_, parent, IDC_ACTIVITY_DATE_TO, 415, 148, 145, 30, regularFont_);
		AL_Button(window_, parent, IDC_ACTIVITY_APPLY, L"Apply Filters", 575, 146, 120, 32, mediumFont_);
		AL_Button(window_, parent, IDC_ACTIVITY_CLEAR, L"Clear", 705, 146, 90, 32, regularFont_);
		activityLogsTable_ = AL_Table(window_, parent, IDC_ACTIVITY_TABLE, 260, 190, 920, 320, regularFont_);
		activityLogsEmpty_ = AL_Label(window_, parent, IDC_ACTIVITY_EMPTY, L"No activity logs match the selected filters.", 280, 335, 880, 24, mediumFont_);
		AL_Label(window_, parent, 11029, L"Selected Log Details", 260, 525, 350, 22, headerFont_);
		activityDetailAccount_ = AL_Label(window_, parent, IDC_ACTIVITY_DETAIL_ACCOUNT, L"Account: —", 270, 552, 420, 20, regularFont_);
		activityDetailAction_ = AL_Label(window_, parent, IDC_ACTIVITY_DETAIL_ACTION, L"Action: —", 700, 552, 460, 20, regularFont_);
		activityDetailModule_ = AL_Label(window_, parent, IDC_ACTIVITY_DETAIL_MODULE, L"Module: —", 270, 576, 420, 20, regularFont_);
		activityDetailTime_ = AL_Label(window_, parent, IDC_ACTIVITY_DETAIL_TIME, L"Date / Time: —", 700, 576, 460, 20, regularFont_);
		activityDetailText_ = AL_Label(window_, parent, IDC_ACTIVITY_DETAIL_TEXT, L"Details: —", 270, 605, 880, 56, regularFont_);
	}

	void Application::ShowActivityLogsPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{
			MessageBoxW(window_, L"Access denied. Administrator privileges are required to view Activity Logs.", L"Access Control", MB_ICONWARNING);
			return;
		}
		ShowPage(pageActivityLogs_);
		RefreshActivityLogs();
	}

	void Application::RefreshActivityLogs()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || !activityLogsTable_) return;
		std::wstring dateFrom = AL_ControlText(window_, IDC_ACTIVITY_DATE_FROM);
		std::wstring dateTo = AL_ControlText(window_, IDC_ACTIVITY_DATE_TO);
		if ((!dateFrom.empty() && !IsValidDate(dateFrom)) || (!dateTo.empty() && !IsValidDate(dateTo)))
		{
			MessageBoxW(window_, L"Enter dates in YYYY-MM-DD format, or leave them blank.", L"Activity Log Filter", MB_ICONWARNING);
			return;
		}
		std::wstring roleFilter = AL_ComboText(window_, IDC_ACTIVITY_ROLE_FILTER);
		std::wstring queryError;
		activityLogRows_ = db_.SearchActivityLogs(
			AL_ControlText(window_, IDC_ACTIVITY_USER_SEARCH),
			AL_ControlText(window_, IDC_ACTIVITY_ACTION_SEARCH),
			L"",
			AL_ComboText(window_, IDC_ACTIVITY_MODULE_FILTER),
			dateFrom, dateTo, AL_ComboText(window_, IDC_ACTIVITY_SORT) != L"Oldest first", queryError);
		ListView_DeleteAllItems(activityLogsTable_);
		if (!queryError.empty())
		{
			activityLogRows_.clear();
			ShowWindow(activityLogsEmpty_, SW_HIDE);
			MessageBoxW(window_, queryError.c_str(), L"Activity Logs", MB_ICONERROR);
			return;
		}
		// Resolve true role from authenticated account store / teacher profiles for legacy logs
		std::vector<ActivityLogRecord> filteredRows;
		filteredRows.reserve(activityLogRows_.size());
		for (auto& log : activityLogRows_)
		{
			if (db_.FindTeacherById(log.accountId) != nullptr)
			{
				log.role = L"Teacher";
			}
			else
			{
				for (const auto& acc : store_.Accounts())
				{
					if (acc.accountId == log.accountId)
					{
						log.role = acc.role == Role::Admin ? L"Admin" : acc.role == Role::Teacher ? L"Teacher" : acc.role == Role::Registrar ? L"Registrar" : L"Student";
						break;
					}
				}
			}
			if (roleFilter.empty() || log.role == roleFilter)
			{
				filteredRows.push_back(log);
			}
		}
		activityLogRows_.swap(filteredRows);
		SetWindowTextW(activityDetailAccount_, L"Account: —"); SetWindowTextW(activityDetailAction_, L"Action: —");
		SetWindowTextW(activityDetailModule_, L"Module: —"); SetWindowTextW(activityDetailTime_, L"Date / Time: —"); SetWindowTextW(activityDetailText_, L"Details: —");
		for (int row = 0; row < static_cast<int>(activityLogRows_.size()); ++row)
		{
			const auto& log = activityLogRows_[row]; LVITEMW item{}; item.mask = LVIF_TEXT | LVIF_PARAM; item.iItem = row;
			item.lParam = static_cast<LPARAM>(log.logId); std::wstring id = std::to_wstring(log.logId); item.pszText = id.data();
			ListView_InsertItem(activityLogsTable_, &item);
			std::wstring roleAction[] = { log.username, log.role, log.action, log.module, log.createdAt };
			for (int col = 0; col < 5; ++col) ListView_SetItemText(activityLogsTable_, row, col + 1, roleAction[col].data());
		}
		ShowWindow(activityLogsEmpty_, activityLogRows_.empty() ? SW_SHOW : SW_HIDE);
	}

	void Application::ShowSelectedActivityLog()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || !activityLogsTable_) return;
		int row = ListView_GetNextItem(activityLogsTable_, -1, LVNI_SELECTED); if (row < 0) return;
		LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = row; if (!ListView_GetItem(activityLogsTable_, &item)) return;
		for (const auto& log : activityLogRows_) if (log.logId == static_cast<int64_t>(item.lParam))
		{
			std::wstring account = L"Account: " + log.username + L" (" + log.role + L") [" + log.accountId + L"]";
			SetWindowTextW(activityDetailAccount_, account.c_str());
			SetWindowTextW(activityDetailAction_, (L"Action: " + log.action).c_str());
			SetWindowTextW(activityDetailModule_, (L"Module: " + log.module).c_str());
			SetWindowTextW(activityDetailTime_, (L"Date / Time: " + log.createdAt).c_str());
			SetWindowTextW(activityDetailText_, (L"Details: " + (log.details.empty() ? L"None" : log.details)).c_str());
			return;
		}
	}

	void Application::RecordActivity(const Account& actor, const std::wstring& action,
		const std::wstring& module, const std::wstring& details)
	{
		ActivityLogRecord log;
		log.accountId = actor.accountId;
		log.username = actor.username;
		log.role = actor.role == Role::Admin ? L"Admin" : actor.role == Role::Teacher ? L"Teacher" : actor.role == Role::Registrar ? L"Registrar" : L"Student";
		log.action = action; log.module = module; log.details = details;
		std::wstring error;
		if (!db_.AddActivityLog(log, error))
		{
			std::wstring diagnostic = L"DFCAMCLP activity log write failed: " + error + L"\n";
			OutputDebugStringW(diagnostic.c_str());
		}
	}
}
