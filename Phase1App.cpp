#include "Phase1App.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <objbase.h>
#include <gdiplus.h>
#include <algorithm>
#include <utility>
#include <filesystem>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace Gdiplus;

namespace dfcamclp
{
	namespace
	{
		constexpr COLORREF Navy = RGB(16, 29, 57);
		constexpr COLORREF Blue = RGB(37, 99, 235);
		constexpr COLORREF Background = RGB(244, 247, 251);
		constexpr COLORREF Text = RGB(30, 41, 59);
		constexpr COLORREF Muted = RGB(100, 116, 139);
		constexpr int IDC_MESSAGE = 9001;

		void SetPage(HWND control, HWND page)
		{
			SetPropW(control, L"DFCAMCLP_PAGE", page);
		}

		HWND Label(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int width, int height, HFONT font)
		{
			DWORD style = WS_CHILD | WS_VISIBLE;
			DWORD exStyle = 0;
			if (id >= 1101 && id <= 1106) exStyle |= WS_EX_TRANSPARENT;
			if (id == IDC_REG_PREVIEW || id == IDC_DASH_PROFILE_PREVIEW) style |= SS_BITMAP | SS_CENTERIMAGE;
			HWND control = CreateWindowExW(exStyle, L"STATIC", text, style, x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			SetPage(control, page);
			SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return control;
		}

		HWND Edit(HWND parent, HWND page, int id, int x, int y, int width, int height, HFONT font, bool password = false)
		{
			DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL;
			if (password) style |= ES_PASSWORD;
			HWND control = CreateWindowExW(0, L"EDIT", L"", style, x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			SetPage(control, page);
			SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return control;
		}

		HWND Button(HWND parent, HWND page, int id, const wchar_t* text, int x, int y, int width, int height, HFONT font)
		{
			HWND control = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			SetPage(control, page);
			SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			return control;
		}

		void SetStaticText(HWND parent, int id, const std::wstring& text)
		{
			HWND control = GetDlgItem(parent, id);
			if (control) SetWindowTextW(control, text.c_str());
		}

		WNDPROC g_originalEditProc = nullptr;
		LRESULT CALLBACK LoginEditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
		{
			if (msg == WM_KEYDOWN && wParam == VK_RETURN)
			{
				HWND parent = GetParent(hwnd);
				SendMessageW(parent, WM_COMMAND, MAKEWPARAM(IDC_LOGIN_BUTTON, BN_CLICKED), reinterpret_cast<LPARAM>(GetDlgItem(parent, IDC_LOGIN_BUTTON)));
				return 0;
			}
			return CallWindowProcW(g_originalEditProc, hwnd, msg, wParam, lParam);
		}

		std::wstring AppComboText(HWND parent, int id)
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

		std::wstring AppControlText(HWND parent, int id)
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
	}

	Application::Application(HINSTANCE instance) : instance_(instance) {}

	int Application::Run(int showCommand)
	{
		if (!Initialize()) { Cleanup(); return 1; }
		ShowWindow(window_, showCommand);
		UpdateWindow(window_);
		MSG message{};
		while (GetMessageW(&message, nullptr, 0, 0) > 0)
		{
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		Cleanup();
		return static_cast<int>(message.wParam);
	}

	bool Application::Initialize()
	{
		HRESULT comStatus = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		if (FAILED(comStatus))
		{
			MessageBoxW(nullptr, L"Windows COM services could not be initialized. The application cannot safely open report-card save dialogs.", L"DFCAMCLP Startup", MB_ICONERROR);
			return false;
		}
		comInitialized_ = true;
		INITCOMMONCONTROLSEX common{ sizeof(common), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES };
		InitCommonControlsEx(&common);
		GdiplusStartupInput input;
		if (GdiplusStartup(&gdiplusToken_, &input, nullptr) != Ok) return false;
		// Login artwork is deployed beside the executable in its assets folder.
		wchar_t modulePath[MAX_PATH]{};
		GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
		const std::filesystem::path assetDirectory = std::filesystem::path(modulePath).parent_path() / L"assets";
		const auto loadLoginAsset = [&](const wchar_t* filename) -> Image* {
			const std::filesystem::path path = assetDirectory / filename;
			if (!std::filesystem::exists(path)) return nullptr;
			Image* image = Image::FromFile(path.c_str(), FALSE);
			if (image && image->GetLastStatus() == Ok) return image;
			delete image;
			return nullptr;
		};
		loginSchoolPhoto_ = loadLoginAsset(L"school_photo.jpg");
		loginSchoolLogo_ = loadLoginAsset(L"school_logo.jpg");
		CreateFonts();
		navyBrush_ = CreateSolidBrush(Navy);
		backgroundBrush_ = CreateSolidBrush(Background);
		cardBrush_ = CreateSolidBrush(RGB(255, 255, 255));
		teacherDarkNavyBrush_ = CreateSolidBrush(RGB(10, 18, 35));
		teacherCardBrush_ = CreateSolidBrush(RGB(13, 25, 48));

		WNDCLASSW windowClass{};
		windowClass.hInstance = instance_;
		windowClass.lpfnWndProc = WindowProc;
		windowClass.lpszClassName = L"DFCAMCLP_PHASE1";
		windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
		windowClass.hbrBackground = backgroundBrush_;
		if (!RegisterClassW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

		window_ = CreateWindowExW(0, windowClass.lpszClassName, L"DFCAMCLP Student Record Management System", (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX) | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1220, 760, nullptr, nullptr, instance_, this);
		if (!window_) return false;

		std::wstring error;
		if (!store_.Load(error)) MessageBoxW(window_, error.c_str(), L"DFCAMCLP", MB_ICONERROR);

		// Initialize text-file storage and migrate any legacy account-store students.
		std::wstring dbError;
		if (!db_.Open(dbError))
		{
			MessageBoxW(window_, dbError.c_str(), L"Database Error", MB_ICONERROR);
		}
		else
		{
			if (!db_.MigrateFromStore(store_.Students(), dbError))
				MessageBoxW(window_, dbError.c_str(), L"Database Migration Error", MB_ICONERROR);
		}

		CreatePages();
		if (!store_.HasAdmin()) ShowSetupPage(); else ShowLoginPage();
		return true;
	}

	void Application::CreateFonts()
	{
		regularFont_ = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
		mediumFont_ = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
		headerFont_ = CreateFontW(-18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
		titleFont_ = CreateFontW(-28, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
	}

	void Application::CreatePages()
	{
		pageSidebar_ = reinterpret_cast<HWND>(static_cast<INT_PTR>(9999));
		pageLogin_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_OWNERDRAW, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageRegister_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_OWNERDRAW, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageSetup_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_OWNERDRAW, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageDashboard_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_OWNERDRAW, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageRecords_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageStudentForm_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageGrades_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageGradeForm_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageStudentGrades_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageAnalytics_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageAttendance_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageAttendForm_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageStudentAttend_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageRanking_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageStudentRanking_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageReportCard_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageStudentReportCard_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageDigitalId_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageMyDigitalId_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageAdminPortfolio_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageStudentPortfolio_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageAchievementForm_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageActivityLogs_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherDashboard_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherStudents_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherChangePass_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherProfile_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherRequests_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherHistory_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherManagement_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageTeacherForm_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageAdminApproval_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageDocumentRequests_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);
		pageLostFound_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1200, 720, window_, nullptr, instance_, nullptr);

		BuildSidebar(pageSidebar_);
		BuildLoginPage(pageLogin_);
		BuildRegistrationPage(pageRegister_);
		BuildSetupPage(pageSetup_);
		BuildDashboardPage(pageDashboard_);
		BuildStudentRecordsPage(pageRecords_);
		BuildStudentFormPage(pageStudentForm_);
		BuildAdminGradesPage(pageGrades_);
		BuildGradeFormPage(pageGradeForm_);
		BuildStudentGradesPage(pageStudentGrades_);
		BuildAcademicAnalyticsPage(pageAnalytics_);
		BuildAdminAttendancePage(pageAttendance_);
		BuildAttendanceFormPage(pageAttendForm_);
		BuildStudentAttendancePage(pageStudentAttend_);
		BuildAdminRankingPage(pageRanking_);
		BuildStudentRankingPage(pageStudentRanking_);
		BuildAdminReportCardPage(pageReportCard_);
		BuildStudentReportCardPage(pageStudentReportCard_);
		BuildAdminDigitalIdPage(pageDigitalId_);
		BuildStudentDigitalIdPage(pageMyDigitalId_);
		BuildAdminPortfolioPage(pageAdminPortfolio_);
		BuildStudentPortfolioPage(pageStudentPortfolio_);
		BuildAchievementFormPage(pageAchievementForm_);
		BuildActivityLogsPage(pageActivityLogs_);
		BuildTeacherDashboardPage(pageTeacherDashboard_);
		BuildTeacherStudentsPage(pageTeacherStudents_);
		BuildTeacherChangePassPage(pageTeacherChangePass_);
		BuildTeacherProfilePage(pageTeacherProfile_);
		BuildTeacherRequestsPage(pageTeacherRequests_);
		BuildTeacherHistoryPage(pageTeacherHistory_);
		BuildTeacherManagementPage(pageTeacherManagement_);
		BuildTeacherFormPage(pageTeacherForm_);
		BuildAdminApprovalPage(pageAdminApproval_);
		BuildDocumentRequestsPage(pageDocumentRequests_);
		BuildLostFoundPage(pageLostFound_);

		// Record original control positions for responsive scaling
		for (HWND page : { pageSidebar_, pageLogin_, pageRegister_, pageSetup_, pageDashboard_, pageRecords_, pageStudentForm_, pageGrades_, pageGradeForm_, pageStudentGrades_, pageAnalytics_, pageAttendance_, pageAttendForm_, pageStudentAttend_, pageRanking_, pageStudentRanking_, pageReportCard_, pageStudentReportCard_, pageDigitalId_, pageMyDigitalId_, pageAdminPortfolio_, pageStudentPortfolio_, pageAchievementForm_, pageActivityLogs_, pageDocumentRequests_, pageLostFound_, pageTeacherDashboard_, pageTeacherStudents_, pageTeacherChangePass_, pageTeacherProfile_, pageTeacherRequests_, pageTeacherHistory_, pageTeacherManagement_, pageTeacherForm_, pageAdminApproval_ })
		{
			if (page)
				RecordOriginalRects(page);
		}
		originalRectsRecorded_ = true;
	}

	void Application::ShowPage(HWND page)
	{
		activePage_ = page;
		bool isDash = (page == pageDashboard_ || page == pageRecords_ || page == pageStudentForm_ ||
			page == pageGrades_ || page == pageGradeForm_ || page == pageStudentGrades_ || page == pageAnalytics_ ||
			page == pageAttendance_ || page == pageAttendForm_ || page == pageStudentAttend_ ||
			page == pageRanking_ || page == pageStudentRanking_ ||
			page == pageReportCard_ || page == pageStudentReportCard_ || page == pageDigitalId_ || page == pageMyDigitalId_ ||
			page == pageAdminPortfolio_ || page == pageStudentPortfolio_ || page == pageAchievementForm_ || page == pageActivityLogs_ || page == pageDocumentRequests_ || page == pageLostFound_ ||
			page == pageTeacherDashboard_ || page == pageTeacherStudents_ || page == pageTeacherChangePass_ || page == pageTeacherProfile_ || page == pageTeacherRequests_ || page == pageTeacherHistory_ || page == pageTeacherManagement_ || page == pageTeacherForm_ || page == pageAdminApproval_);

		ShowWindow(pageLogin_, SW_HIDE);
		ShowWindow(pageRegister_, SW_HIDE);
		ShowWindow(pageSetup_, SW_HIDE);
		ShowWindow(pageDashboard_, SW_HIDE);
		ShowWindow(pageRecords_, SW_HIDE);
		ShowWindow(pageStudentForm_, SW_HIDE);
		ShowWindow(pageGrades_, SW_HIDE);
		ShowWindow(pageGradeForm_, SW_HIDE);
		ShowWindow(pageStudentGrades_, SW_HIDE);
		ShowWindow(pageAnalytics_, SW_HIDE);
		ShowWindow(pageAttendance_, SW_HIDE);
		ShowWindow(pageAttendForm_, SW_HIDE);
		ShowWindow(pageStudentAttend_, SW_HIDE);
		ShowWindow(pageRanking_, SW_HIDE);
		ShowWindow(pageStudentRanking_, SW_HIDE);
		ShowWindow(pageReportCard_, SW_HIDE);
		ShowWindow(pageStudentReportCard_, SW_HIDE);
		ShowWindow(pageDigitalId_, SW_HIDE);
		ShowWindow(pageMyDigitalId_, SW_HIDE);
		ShowWindow(pageAdminPortfolio_, SW_HIDE);
		ShowWindow(pageStudentPortfolio_, SW_HIDE);
		ShowWindow(pageAchievementForm_, SW_HIDE);
		ShowWindow(pageActivityLogs_, SW_HIDE);
		if (pageDocumentRequests_) ShowWindow(pageDocumentRequests_, SW_HIDE);
		if (pageLostFound_) ShowWindow(pageLostFound_, SW_HIDE);
		if (pageTeacherDashboard_) ShowWindow(pageTeacherDashboard_, SW_HIDE);
		if (pageTeacherStudents_) ShowWindow(pageTeacherStudents_, SW_HIDE);
		if (pageTeacherChangePass_) ShowWindow(pageTeacherChangePass_, SW_HIDE);
		if (pageTeacherProfile_) ShowWindow(pageTeacherProfile_, SW_HIDE);
		if (pageTeacherRequests_) ShowWindow(pageTeacherRequests_, SW_HIDE);
		if (pageTeacherHistory_) ShowWindow(pageTeacherHistory_, SW_HIDE);
		if (pageTeacherManagement_) ShowWindow(pageTeacherManagement_, SW_HIDE);
		if (pageTeacherForm_) ShowWindow(pageTeacherForm_, SW_HIDE);
		if (pageAdminApproval_) ShowWindow(pageAdminApproval_, SW_HIDE);

		struct Param { HWND sel; bool isDashState; HWND win; HWND side; };
		Param p{ page, isDash, window_, pageSidebar_ };

		EnumChildWindows(window_, [](HWND child, LPARAM parameter) -> BOOL
		{
			auto& info = *reinterpret_cast<Param*>(parameter);
			HWND assigned = static_cast<HWND>(GetPropW(child, L"DFCAMCLP_PAGE"));
			if (assigned)
			{
				bool visible = false;
				if (assigned == info.side)
				{
					visible = info.isDashState;
				}
				else
				{
					visible = (assigned == info.sel);
				}
				ShowWindow(child, visible ? SW_SHOW : SW_HIDE);
			}
			return TRUE;
		}, reinterpret_cast<LPARAM>(&p));

		if (isDash)
		{
			bool admin = (hasCurrentAccount_ && currentAccount_.role == Role::Admin);
			bool teacher = (hasCurrentAccount_ && currentAccount_.role == Role::Teacher);
			bool registrar = (hasCurrentAccount_ && currentAccount_.role == Role::Registrar);

			HWND recBtn = GetDlgItem(window_, IDC_DASH_STUDENT_RECORDS);
			if (recBtn) ShowWindow(recBtn, admin ? SW_SHOW : SW_HIDE);
			HWND analyticsBtn = GetDlgItem(window_, IDC_NAV_ANALYTICS);
			if (analyticsBtn) ShowWindow(analyticsBtn, admin ? SW_SHOW : SW_HIDE);
			HWND activityBtn = GetDlgItem(window_, IDC_NAV_ACTIVITY_LOGS);
			if (activityBtn) ShowWindow(activityBtn, admin ? SW_SHOW : SW_HIDE);
			HWND teacherBtn = GetDlgItem(window_, IDC_NAV_TEACHER_MANAGEMENT);
			if (teacherBtn) ShowWindow(teacherBtn, admin ? SW_SHOW : SW_HIDE);
			HWND approvalBtn = GetDlgItem(window_, IDC_NAV_APPROVAL_REQUESTS);
			if (approvalBtn) ShowWindow(approvalBtn, admin ? SW_SHOW : SW_HIDE);
			HWND documentRequestsBtn = GetDlgItem(window_, IDC_NAV_DOCUMENT_REQUESTS);
			if (documentRequestsBtn) ShowWindow(documentRequestsBtn, (admin || registrar || (!teacher && hasCurrentAccount_)) ? SW_SHOW : SW_HIDE);
			HWND lostFoundBtn = GetDlgItem(window_, IDC_NAV_LOST_FOUND);
			if (lostFoundBtn) ShowWindow(lostFoundBtn, (admin || (hasCurrentAccount_ && currentAccount_.role == Role::Student)) ? SW_SHOW : SW_HIDE);
			HWND teacherDashBtn = GetDlgItem(window_, IDC_NAV_TEACHER_DASHBOARD);
			if (teacherDashBtn) ShowWindow(teacherDashBtn, SW_HIDE);

			HWND tAssigned = GetDlgItem(window_, IDC_TEACHER_NAV_ASSIGNED);
			if (tAssigned) ShowWindow(tAssigned, teacher ? SW_SHOW : SW_HIDE);
			HWND tReqs = GetDlgItem(window_, IDC_TEACHER_NAV_REQUESTS);
			if (tReqs) ShowWindow(tReqs, teacher ? SW_SHOW : SW_HIDE);
			HWND tHist = GetDlgItem(window_, IDC_TEACHER_NAV_HISTORY);
			if (tHist) ShowWindow(tHist, teacher ? SW_SHOW : SW_HIDE);
			HWND tProf = GetDlgItem(window_, IDC_TEACHER_NAV_PROFILE);
			if (tProf) ShowWindow(tProf, teacher ? SW_SHOW : SW_HIDE);
			HWND tChgPass = GetDlgItem(window_, IDC_TEACHER_NAV_CHANGE_PASS);
			if (tChgPass) ShowWindow(tChgPass, teacher ? SW_SHOW : SW_HIDE);
			HWND logoutBtn = GetDlgItem(window_, IDC_DASH_LOGOUT);
			if (logoutBtn) ShowWindow(logoutBtn, SW_SHOW);
			HWND userInfoLbl = GetDlgItem(window_, IDC_DASH_USER_INFO);
			if (userInfoLbl) ShowWindow(userInfoLbl, SW_SHOW);
			HWND signedInLbl = GetDlgItem(window_, 1411);
			if (signedInLbl) ShowWindow(signedInLbl, SW_SHOW);

			HWND gBtn = GetDlgItem(window_, IDC_NAV_GRADES);
			if (gBtn) ShowWindow(gBtn, (teacher || registrar) ? SW_HIDE : SW_SHOW);
			HWND aBtn = GetDlgItem(window_, IDC_NAV_ATTENDANCE);
			if (aBtn) ShowWindow(aBtn, (teacher || registrar) ? SW_HIDE : SW_SHOW);
			HWND rkBtn = GetDlgItem(window_, IDC_NAV_RANKING);
			if (rkBtn) ShowWindow(rkBtn, (teacher || registrar) ? SW_HIDE : SW_SHOW);
			HWND rcBtn2 = GetDlgItem(window_, IDC_NAV_REPORTS);
			if (rcBtn2) ShowWindow(rcBtn2, (teacher || registrar) ? SW_HIDE : SW_SHOW);
			HWND idBtn = GetDlgItem(window_, IDC_NAV_DIGITAL_ID);
			if (idBtn) ShowWindow(idBtn, (teacher || registrar) ? SW_HIDE : SW_SHOW);
			HWND pBtn = GetDlgItem(window_, IDC_NAV_PORTFOLIO);
			if (pBtn) ShowWindow(pBtn, (teacher || registrar) ? SW_HIDE : SW_SHOW);
		}

		RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
	}

	void Application::ShowLoginPage()
	{
		ShowPage(pageLogin_);
		loginPasswordVisible_ = false;
		HWND passEdit = GetDlgItem(window_, IDC_LOGIN_PASSWORD);
		if (passEdit) SendMessageW(passEdit, EM_SETPASSWORDCHAR, static_cast<WPARAM>(L'\x25CF'), 0);
		SetDlgItemTextW(window_, IDC_LOGIN_TOGGLE_PASS, L"Show");
		SetWindowTextW(GetDlgItem(window_, IDC_LOGIN_USERNAME), rememberUsername_.c_str());
		CheckDlgButton(window_, IDC_LOGIN_REMEMBER, rememberMe_ ? BST_CHECKED : BST_UNCHECKED);
		SetFocus(GetDlgItem(window_, IDC_LOGIN_USERNAME));
	}

	void Application::ShowRegistrationPage()
	{
		selectedPicturePath_.clear();
		ClearPreview(GetDlgItem(window_, IDC_REG_PREVIEW));
		ShowPage(pageRegister_);
	}

	void Application::ShowSetupPage()
	{
		ShowPage(pageSetup_);
	}

	void Application::BuildSidebar(HWND parent)
	{
		Label(window_, parent, 1401, L"DFCAMCLP", 22, 22, 190, 28, headerFont_);
		Label(window_, parent, 1410, L"Student Record System", 22, 50, 190, 20, regularFont_);

		Button(window_, parent, IDC_NAV_DASHBOARD, L"Dashboard", 18, 92, 194, 32, regularFont_);
		Button(window_, parent, IDC_DASH_STUDENT_RECORDS, L"Student Records", 18, 132, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_GRADES, L"Grade Management", 18, 172, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_ANALYTICS, L"Academic Analytics", 18, 212, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_ATTENDANCE, L"Attendance", 18, 252, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_RANKING, L"Academic Ranking", 18, 292, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_REPORTS, L"Report Cards", 18, 332, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_DIGITAL_ID, L"Digital Student ID", 18, 372, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_PORTFOLIO, L"My Portfolio", 18, 412, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_ACTIVITY_LOGS, L"Activity Logs", 18, 452, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_TEACHER_MANAGEMENT, L"Teacher Accounts", 18, 492, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_APPROVAL_REQUESTS, L"Approval Requests", 18, 532, 194, 32, regularFont_);
		Button(window_, parent, IDC_NAV_DOCUMENT_REQUESTS, L"Document Requests", 18, 566, 194, 26, regularFont_);
		Button(window_, parent, IDC_NAV_LOST_FOUND, L"Lost && Found", 18, 596, 194, 26, regularFont_);
		Button(window_, parent, IDC_NAV_TEACHER_DASHBOARD, L"Teacher Portal", 18, 132, 194, 32, regularFont_);

		// Teacher navigation buttons
		Button(window_, parent, IDC_TEACHER_NAV_ASSIGNED, L"My Assigned Subjects", 18, 136, 194, 36, regularFont_);
		Button(window_, parent, IDC_TEACHER_NAV_REQUESTS, L"Grade Requests", 18, 180, 194, 36, regularFont_);
		Button(window_, parent, IDC_TEACHER_NAV_HISTORY, L"My Request History", 18, 224, 194, 36, regularFont_);
		Button(window_, parent, IDC_TEACHER_NAV_PROFILE, L"Teacher Profile", 18, 268, 194, 36, regularFont_);
		Button(window_, parent, IDC_TEACHER_NAV_CHANGE_PASS, L"Change Password", 18, 312, 194, 36, regularFont_);

		Label(window_, parent, 1411, L"Signed in as:", 22, 626, 186, 18, regularFont_);
		Label(window_, parent, IDC_DASH_USER_INFO, L"", 22, 646, 186, 22, mediumFont_);
		Button(window_, parent, IDC_DASH_LOGOUT, L"Log Out", 18, 674, 194, 36, regularFont_);
	}

	void Application::BuildLoginPage(HWND parent)
	{
		Label(window_, parent, 1101, L"DFCAMCLP", 38, 42, 200, 30, mediumFont_);
		Label(window_, parent, 1102, L"Student Record", 48, 400, 350, 45, titleFont_);
		Label(window_, parent, 1103, L"Management System", 48, 445, 370, 45, titleFont_);
		Label(window_, parent, 1104, L"Grades, attendance, rankings and student records in one", 48, 515, 380, 24, regularFont_);
		Label(window_, parent, 1105, L"secure desktop application.", 48, 542, 330, 24, regularFont_);
		Label(window_, parent, 1106, L"\x00A9 2026 DFCAMCLP", 48, 660, 220, 22, regularFont_);
		Label(window_, parent, 1107, L"Welcome back", 620, 170, 400, 45, titleFont_);
		Label(window_, parent, 1108, L"Sign in to continue to your account", 620, 222, 400, 25, regularFont_);
		Label(window_, parent, 1109, L"Username or Student ID", 620, 270, 400, 22, regularFont_);
		HWND userEdit = Edit(window_, parent, IDC_LOGIN_USERNAME, 620, 295, 380, 38, regularFont_);
		Label(window_, parent, 1110, L"Password", 620, 350, 400, 22, regularFont_);
		HWND passEdit = Edit(window_, parent, IDC_LOGIN_PASSWORD, 620, 375, 310, 38, regularFont_, true);
		Button(window_, parent, IDC_LOGIN_TOGGLE_PASS, L"Show", 936, 375, 64, 38, regularFont_);

		if (!g_originalEditProc)
		{
			g_originalEditProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(passEdit, GWLP_WNDPROC));
		}
		SetWindowLongPtrW(userEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(LoginEditSubclassProc));
		SetWindowLongPtrW(passEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(LoginEditSubclassProc));

		HWND remember = CreateWindowExW(0, L"BUTTON", L"Remember me", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 620, 430, 150, 25, window_, reinterpret_cast<HMENU>(IDC_LOGIN_REMEMBER), instance_, nullptr);
		SetPage(remember, parent);
		SendMessageW(remember, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		Button(window_, parent, IDC_LOGIN_FORGOT, L"Forgot password?", 850, 430, 150, 25, regularFont_);
		Button(window_, parent, IDC_LOGIN_BUTTON, L"Log In", 620, 475, 380, 42, mediumFont_);
		Label(window_, parent, 1111, L"New student?", 620, 535, 95, 25, regularFont_);
		Button(window_, parent, IDC_LOGIN_REGISTER, L"Register for a student account", 720, 532, 280, 28, mediumFont_);
	}

	void Application::BuildRegistrationPage(HWND parent)
	{
		Label(window_, parent, 1201, L"DFCAMCLP", 72, 55, 200, 30, mediumFont_);
		Label(window_, parent, 1202, L"Create a student account", 380, 85, 500, 42, titleFont_);
		Label(window_, parent, 1203, L"Your account is linked to an existing DFCAMCLP student record.", 380, 135, 520, 25, regularFont_);

		Label(window_, parent, 1204, L"Student ID", 380, 180, 360, 22, regularFont_);
		Edit(window_, parent, IDC_REG_STUDENT_ID, 380, 205, 460, 36, regularFont_);
		Label(window_, parent, 1205, L"Student Full Name", 380, 250, 360, 22, regularFont_);
		Edit(window_, parent, IDC_REG_FULL_NAME, 380, 275, 460, 36, regularFont_);
		Label(window_, parent, 1206, L"Choose Username", 380, 320, 360, 22, regularFont_);
		Edit(window_, parent, IDC_REG_USERNAME, 380, 345, 460, 36, regularFont_);
		Label(window_, parent, 1207, L"Password", 380, 390, 360, 22, regularFont_);
		Edit(window_, parent, IDC_REG_PASSWORD, 380, 415, 460, 36, regularFont_, true);

		Label(window_, parent, 1208, L"Confirm Password", 380, 460, 360, 22, regularFont_);
		Edit(window_, parent, IDC_REG_CONFIRM, 380, 485, 460, 36, regularFont_, true);

		Label(window_, parent, 1209, L"Profile picture (Optional)", 880, 180, 250, 22, regularFont_);
		Label(window_, parent, IDC_REG_PREVIEW, L"No picture selected", 880, 205, 250, 80, regularFont_);
		Button(window_, parent, IDC_REG_BROWSE, L"Choose picture", 880, 295, 125, 34, regularFont_);
		Button(window_, parent, IDC_REG_REMOVE, L"Remove", 1015, 295, 115, 34, regularFont_);

		Button(window_, parent, IDC_REG_SUBMIT, L"Create student account", 380, 545, 220, 40, mediumFont_);
		Button(window_, parent, IDC_REG_BACK, L"Back to login", 620, 545, 220, 40, regularFont_);
		Label(window_, parent, IDC_MESSAGE, L"", 380, 605, 540, 30, regularFont_);
	}

	void Application::BuildSetupPage(HWND parent)
	{
		Label(window_, parent, 1301, L"DFCAMCLP", 72, 55, 200, 30, mediumFont_);
		Label(window_, parent, 1302, L"Secure first-time setup", 380, 85, 500, 42, titleFont_);
		Label(window_, parent, 1303, L"Create the initial authorized administrator and one student record.", 380, 135, 560, 25, regularFont_);
		Label(window_, parent, 1304, L"No default admin password is created.", 380, 162, 420, 22, regularFont_);

		Label(window_, parent, 1305, L"Initial Student ID", 380, 205, 380, 22, regularFont_);
		Edit(window_, parent, IDC_SETUP_STUDENT_ID, 380, 230, 460, 36, regularFont_);
		Label(window_, parent, 1306, L"Initial Student Full Name", 380, 275, 380, 22, regularFont_);
		Edit(window_, parent, IDC_SETUP_FULL_NAME, 380, 300, 460, 36, regularFont_);
		Label(window_, parent, 1307, L"Admin Username", 380, 345, 380, 22, regularFont_);
		Edit(window_, parent, IDC_SETUP_ADMIN_USER, 380, 370, 460, 36, regularFont_);
		Label(window_, parent, 1308, L"Admin Password", 380, 415, 380, 22, regularFont_);
		Edit(window_, parent, IDC_SETUP_ADMIN_PASSWORD, 380, 440, 460, 36, regularFont_, true);
		Label(window_, parent, 1309, L"Confirm Admin Password", 380, 485, 380, 22, regularFont_);
		Edit(window_, parent, IDC_SETUP_ADMIN_CONFIRM, 380, 510, 460, 36, regularFont_, true);

		Button(window_, parent, IDC_SETUP_SUBMIT, L"Finish secure setup", 380, 565, 220, 40, mediumFont_);
		Label(window_, parent, IDC_MESSAGE, L"", 380, 620, 540, 28, regularFont_);
	}

	void Application::BuildDashboardPage(HWND parent)
	{
		Label(window_, parent, 1403, L"Dashboard Overview", 260, 30, 500, 38, titleFont_);
		Label(window_, parent, 1404, L"Welcome to the DFCAMCLP Student Record Management System.", 260, 72, 700, 24, regularFont_);

		// Stat Card 1: Total Students
		Label(window_, parent, 1420, L"Total Students", 280, 130, 200, 20, regularFont_);
		Label(window_, parent, IDC_DASH_STAT_TOTAL, L"0", 280, 155, 200, 38, titleFont_);
		Label(window_, parent, 1421, L"Registered in system", 280, 200, 200, 20, regularFont_);

		// Stat Card 2: Active Students
		Label(window_, parent, 1422, L"Active Students", 535, 130, 200, 20, regularFont_);
		Label(window_, parent, IDC_DASH_STAT_ACTIVE, L"0", 535, 155, 200, 38, titleFont_);
		Label(window_, parent, 1423, L"Regular & Irregular", 535, 200, 200, 20, regularFont_);

		// Profile Card
		Label(window_, parent, 1406, L"Account Profile", 790, 130, 200, 20, regularFont_);
		Label(window_, parent, IDC_DASH_PROFILE_PREVIEW, L"No picture", 790, 155, 90, 75, regularFont_);
		Button(window_, parent, IDC_DASH_PROFILE_BROWSE, L"Change", 895, 158, 100, 32, regularFont_);
		Button(window_, parent, IDC_DASH_PROFILE_REMOVE, L"Remove", 895, 198, 100, 32, regularFont_);

		// System details card
		Label(window_, parent, 1424, L"System Information & Shortcuts", 280, 275, 400, 24, headerFont_);
		Label(window_, parent, 1405, L"", 280, 310, 850, 280, regularFont_);
		BuildAdminCommandCenter(parent);
	}

	void Application::BuildAdminCommandCenter(HWND parent)
	{
		Label(window_, parent, IDC_DASH_ADMIN_TITLE, L"Administrative Command Center", 260, 22, 620, 36, titleFont_);
		Label(window_, parent, IDC_DASH_ADMIN_GREETING, L"", 262, 60, 500, 20, mediumFont_);
		Label(window_, parent, IDC_DASH_ADMIN_DATE, L"", 930, 35, 230, 24, regularFont_);
		Label(window_, parent, IDC_DASH_ADMIN_SECTION_STAFF, L"STUDENTS AND STAFF", 260, 82, 350, 18, mediumFont_);
		Label(window_, parent, IDC_DASH_ADMIN_SECTION_SERVICES, L"DOCUMENT REQUESTS AND LOST & FOUND", 260, 168, 500, 18, mediumFont_);
		Label(window_, parent, IDC_DASH_ADMIN_SECTION_ATTENDANCE, L"TODAY'S ATTENDANCE", 260, 252, 350, 18, mediumFont_);
		Label(window_, parent, IDC_DASH_ADMIN_SECTION_TASKS, L"PENDING TASKS", 260, 334, 400, 20, headerFont_);
		Label(window_, parent, IDC_DASH_ADMIN_SECTION_ACTIVITY, L"RECENT ACTIVITY", 780, 334, 380, 20, headerFont_);

		const struct StatControl { int labelId; int valueId; const wchar_t* label; int x; int y; int width; } stats[] = {
			{IDC_DASH_ADMIN_LABEL_TOTAL_STUDENTS, IDC_DASH_ADMIN_TOTAL_STUDENTS, L"Total Students", 272, 101, 200},
			{IDC_DASH_ADMIN_LABEL_TOTAL_TEACHERS, IDC_DASH_ADMIN_TOTAL_TEACHERS, L"Total Teachers", 502, 101, 200},
			{IDC_DASH_ADMIN_LABEL_ACTIVE_STUDENTS, IDC_DASH_ADMIN_ACTIVE_STUDENTS, L"Active Students", 732, 101, 200},
			{IDC_DASH_ADMIN_LABEL_ENROLLMENTS, IDC_DASH_ADMIN_ENROLLMENTS, L"Total Enrollments", 962, 101, 205},
			{IDC_DASH_ADMIN_LABEL_DOC_PENDING, IDC_DASH_ADMIN_DOC_PENDING, L"Pending Requests", 264, 188, 132},
			{IDC_DASH_ADMIN_LABEL_DOC_PROCESSING, IDC_DASH_ADMIN_DOC_PROCESSING, L"Processing", 417, 188, 132},
			{IDC_DASH_ADMIN_LABEL_DOC_READY, IDC_DASH_ADMIN_DOC_READY, L"Ready for Release", 570, 188, 132},
			{IDC_DASH_ADMIN_LABEL_FOUND_AVAILABLE, IDC_DASH_ADMIN_FOUND_AVAILABLE, L"Available Found Items", 723, 188, 132},
			{IDC_DASH_ADMIN_LABEL_CLAIMS_PENDING, IDC_DASH_ADMIN_CLAIMS_PENDING, L"Pending Claims", 876, 188, 132},
			{IDC_DASH_ADMIN_LABEL_ITEMS_CLAIMED, IDC_DASH_ADMIN_ITEMS_CLAIMED, L"Claimed Items", 1029, 188, 132},
			{IDC_DASH_ADMIN_LABEL_ATTEND_PRESENT, IDC_DASH_ADMIN_ATTEND_PRESENT, L"Present Today", 272, 272, 190},
			{IDC_DASH_ADMIN_LABEL_ATTEND_ABSENT, IDC_DASH_ADMIN_ATTEND_ABSENT, L"Absent Today", 492, 272, 190},
			{IDC_DASH_ADMIN_LABEL_ATTEND_LATE, IDC_DASH_ADMIN_ATTEND_LATE, L"Late Today", 712, 272, 190},
		};
		for (const auto& stat : stats)
		{
			Label(window_, parent, stat.labelId, stat.label, stat.x, stat.y, stat.width, 18, regularFont_);
			Label(window_, parent, stat.valueId, L"—", stat.x, stat.y + 20, stat.width, 28, headerFont_);
		}
		Button(window_, parent, IDC_DASH_ADMIN_REFRESH, L"Refresh dashboard", 975, 278, 185, 34, regularFont_);

		dashboardAdminTasks_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
			WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
			252, 360, 500, 320, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_DASH_ADMIN_TASKS)), GetModuleHandleW(nullptr), nullptr);
		SetPage(dashboardAdminTasks_, parent);
		SendMessageW(dashboardAdminTasks_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		ListView_SetExtendedListViewStyle(dashboardAdminTasks_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
		const wchar_t* taskColumns[] = {L"Type", L"Record ID", L"Student / item", L"Status", L"Submitted"};
		const int taskWidths[] = {92, 115, 112, 91, 90};
		for (int i = 0; i < 5; ++i) { LVCOLUMNW column{}; column.mask = LVCF_TEXT | LVCF_WIDTH; column.pszText = const_cast<LPWSTR>(taskColumns[i]); column.cx = taskWidths[i]; ListView_InsertColumn(dashboardAdminTasks_, i, &column); }
		dashboardAdminTasksEmpty_ = Label(window_, parent, IDC_DASH_ADMIN_TASKS_EMPTY, L"No pending tasks.", 270, 390, 465, 24, regularFont_);
		ShowWindow(dashboardAdminTasksEmpty_, SW_HIDE);

		dashboardAdminActivity_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
			WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
			770, 360, 402, 320, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_DASH_ADMIN_ACTIVITY)), GetModuleHandleW(nullptr), nullptr);
		SetPage(dashboardAdminActivity_, parent);
		SendMessageW(dashboardAdminActivity_, WM_SETFONT, reinterpret_cast<WPARAM>(regularFont_), TRUE);
		ListView_SetExtendedListViewStyle(dashboardAdminActivity_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
		const wchar_t* activityColumns[] = {L"When", L"Activity / record", L"Account"};
		const int activityWidths[] = {105, 200, 95};
		for (int i = 0; i < 3; ++i) { LVCOLUMNW column{}; column.mask = LVCF_TEXT | LVCF_WIDTH; column.pszText = const_cast<LPWSTR>(activityColumns[i]); column.cx = activityWidths[i]; ListView_InsertColumn(dashboardAdminActivity_, i, &column); }
		dashboardAdminActivityEmpty_ = Label(window_, parent, IDC_DASH_ADMIN_ACTIVITY_EMPTY, L"No recent activity.", 788, 390, 365, 24, regularFont_);
		ShowWindow(dashboardAdminActivityEmpty_, SW_HIDE);
	}

	void Application::RefreshAdminCommandCenter()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || !dashboardAdminTasks_ || !dashboardAdminActivity_) return;
		auto setValue = [&](int id, const std::wstring& value) { SetWindowTextW(GetDlgItem(window_, id), value.c_str()); };
		setValue(IDC_DASH_ADMIN_GREETING, L"Administrator: " + currentAccount_.username);
		setValue(IDC_DASH_ADMIN_DATE, L"Today: " + CurrentDateIso());
		const auto students = db_.LoadAll();
		const auto& teachers = store_.Accounts();
		const size_t teacherCount = static_cast<size_t>(std::count_if(teachers.begin(), teachers.end(), [](const Account& account) { return account.role == Role::Teacher; }));
		const size_t enrollmentCount = static_cast<size_t>(std::count_if(students.begin(), students.end(), [](const StudentRecord& student) { return !student.enrollmentDate.empty(); }));
		setValue(IDC_DASH_ADMIN_TOTAL_STUDENTS, std::to_wstring(students.size()));
		setValue(IDC_DASH_ADMIN_TOTAL_TEACHERS, std::to_wstring(teacherCount));
		setValue(IDC_DASH_ADMIN_ACTIVE_STUDENTS, std::to_wstring(db_.CountActive()));
		setValue(IDC_DASH_ADMIN_ENROLLMENTS, std::to_wstring(enrollmentCount));

		std::wstring documentError, itemError, claimError, activityError;
		const auto documents = db_.GetDocumentRequests(currentAccount_, documentError);
		const auto items = db_.GetLostFoundItems(currentAccount_, itemError);
		const auto claims = db_.GetLostFoundClaims(currentAccount_, claimError);
		setValue(IDC_DASH_ADMIN_DOC_PENDING, documentError.empty() ? std::to_wstring(std::count_if(documents.begin(), documents.end(), [](const auto& row) { return row.status == L"Pending"; })) : L"Unavailable");
		setValue(IDC_DASH_ADMIN_DOC_PROCESSING, documentError.empty() ? std::to_wstring(std::count_if(documents.begin(), documents.end(), [](const auto& row) { return row.status == L"Processing"; })) : L"Unavailable");
		setValue(IDC_DASH_ADMIN_DOC_READY, documentError.empty() ? std::to_wstring(std::count_if(documents.begin(), documents.end(), [](const auto& row) { return row.status == L"Ready for Release"; })) : L"Unavailable");
		setValue(IDC_DASH_ADMIN_FOUND_AVAILABLE, itemError.empty() ? std::to_wstring(std::count_if(items.begin(), items.end(), [](const auto& row) { return row.reportType == L"Found" && (row.status == L"Reported" || row.status == L"Under Review" || row.status == L"Available" || row.status == L"Claim Pending" || row.status == L"Open"); })) : L"Unavailable");
		setValue(IDC_DASH_ADMIN_CLAIMS_PENDING, claimError.empty() ? std::to_wstring(std::count_if(claims.begin(), claims.end(), [](const auto& row) { return row.status == L"Pending"; })) : L"Unavailable");
		setValue(IDC_DASH_ADMIN_ITEMS_CLAIMED, itemError.empty() ? std::to_wstring(std::count_if(items.begin(), items.end(), [](const auto& row) { return row.status == L"Claimed"; })) : L"Unavailable");

		const std::wstring today = CurrentDateIso();
		const auto attendance = db_.GetAttendance(L"", today);
		setValue(IDC_DASH_ADMIN_ATTEND_PRESENT, std::to_wstring(std::count_if(attendance.begin(), attendance.end(), [](const auto& row) { return row.status == L"Present"; })));
		setValue(IDC_DASH_ADMIN_ATTEND_ABSENT, std::to_wstring(std::count_if(attendance.begin(), attendance.end(), [](const auto& row) { return row.status == L"Absent"; })));
		setValue(IDC_DASH_ADMIN_ATTEND_LATE, std::to_wstring(std::count_if(attendance.begin(), attendance.end(), [](const auto& row) { return row.status == L"Late"; })));

		dashboardAdminTaskRows_.clear();
		for (const auto& request : documents)
			if (documentError.empty() && (request.status == L"Pending" || request.status == L"Processing" || request.status == L"Ready for Release"))
				dashboardAdminTaskRows_.push_back({L"Document", request.requestId, L"", request.studentName, request.status, request.submittedAt});
		for (const auto& item : items)
			if (itemError.empty() && (item.status == L"Reported" || item.status == L"Under Review"))
				dashboardAdminTaskRows_.push_back({L"Item review", item.itemId, item.itemId, item.itemName, item.status, item.createdAt});
		for (const auto& claim : claims)
			if (claimError.empty() && claim.status == L"Pending")
				dashboardAdminTaskRows_.push_back({L"Claim review", claim.claimId, claim.itemId, claim.claimantName, claim.status, claim.submittedAt});
		std::stable_sort(dashboardAdminTaskRows_.begin(), dashboardAdminTaskRows_.end(), [](const auto& a, const auto& b) { return a.submittedAt > b.submittedAt; });
		ListView_DeleteAllItems(dashboardAdminTasks_);
		for (size_t i = 0; i < dashboardAdminTaskRows_.size(); ++i)
		{
			const auto& task = dashboardAdminTaskRows_[i];
			LVITEMW row{}; row.mask = LVIF_TEXT | LVIF_PARAM; row.iItem = static_cast<int>(i); row.lParam = static_cast<LPARAM>(i); row.pszText = const_cast<LPWSTR>(task.type.c_str());
			int inserted = ListView_InsertItem(dashboardAdminTasks_, &row);
			std::wstring values[] = {task.recordId, task.name, task.status, task.submittedAt};
			for (int col = 0; col < 4; ++col) ListView_SetItemText(dashboardAdminTasks_, inserted, col + 1, values[col].data());
		}
		if (!documentError.empty() || !itemError.empty() || !claimError.empty())
			SetWindowTextW(dashboardAdminTasksEmpty_, L"Some service data is unavailable. Check Document Requests and Lost & Found.");
		else SetWindowTextW(dashboardAdminTasksEmpty_, L"No pending tasks.");
		ShowWindow(dashboardAdminTasksEmpty_, dashboardAdminTaskRows_.empty() ? SW_SHOW : SW_HIDE);

		dashboardAdminActivityRows_ = db_.SearchActivityLogs(L"", L"", L"", L"", L"", L"", true, activityError);
		ListView_DeleteAllItems(dashboardAdminActivity_);
		if (activityError.empty())
		{
			if (dashboardAdminActivityRows_.size() > 10) dashboardAdminActivityRows_.resize(10);
			for (size_t i = 0; i < dashboardAdminActivityRows_.size(); ++i)
			{
				const auto& log = dashboardAdminActivityRows_[i];
				std::wstring when = log.createdAt;
				if (when.size() > 16) when.resize(16);
				std::wstring action = log.action;
				if (!log.details.empty()) action += L" — " + log.details;
				LVITEMW row{}; row.mask = LVIF_TEXT | LVIF_PARAM; row.iItem = static_cast<int>(i); row.lParam = static_cast<LPARAM>(log.logId); row.pszText = when.data();
				int inserted = ListView_InsertItem(dashboardAdminActivity_, &row);
				ListView_SetItemText(dashboardAdminActivity_, inserted, 1, action.data());
				ListView_SetItemText(dashboardAdminActivity_, inserted, 2, const_cast<LPWSTR>(log.username.c_str()));
			}
		}
		SetWindowTextW(dashboardAdminActivityEmpty_, activityError.empty() ? L"No recent activity." : L"Activity history is unavailable.");
		ShowWindow(dashboardAdminActivityEmpty_, dashboardAdminActivityRows_.empty() ? SW_SHOW : SW_HIDE);
		InvalidateRect(pageDashboard_, nullptr, TRUE);
	}

	void Application::OpenSelectedAdminTask()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || !dashboardAdminTasks_) return;
		int rowIndex = ListView_GetNextItem(dashboardAdminTasks_, -1, LVNI_SELECTED);
		if (rowIndex < 0) return;
		LVITEMW selected{}; selected.mask = LVIF_PARAM; selected.iItem = rowIndex;
		if (!ListView_GetItem(dashboardAdminTasks_, &selected) || selected.lParam < 0 || static_cast<size_t>(selected.lParam) >= dashboardAdminTaskRows_.size()) return;
		const auto task = dashboardAdminTaskRows_[static_cast<size_t>(selected.lParam)];
		if (task.type == L"Document")
		{
			ShowDocumentRequestsPage();
			SetWindowTextW(documentRequestSearch_, L"");
			SendMessageW(documentRequestTypeFilter_, CB_SETCURSEL, 0, 0);
			SendMessageW(documentRequestStatusFilter_, CB_SETCURSEL, 0, 0);
			RefreshDocumentRequests();
			for (int i = 0; i < ListView_GetItemCount(documentRequestTable_); ++i)
			{
				LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = i;
				if (ListView_GetItem(documentRequestTable_, &item) && item.lParam >= 0 && static_cast<size_t>(item.lParam) < documentRequestRows_.size() && documentRequestRows_[item.lParam].requestId == task.recordId)
				{
					ListView_SetItemState(documentRequestTable_, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
					ListView_EnsureVisible(documentRequestTable_, i, FALSE);
					LoadSelectedDocumentRequestForReview();
					return;
				}
			}
		}
		else
		{
			ShowLostFoundPage();
			SetWindowTextW(lostFoundSearch_, L"");
			SendMessageW(lostFoundCategoryFilter_, CB_SETCURSEL, 0, 0);
			SendMessageW(lostFoundTypeFilter_, CB_SETCURSEL, 0, 0);
			SendMessageW(lostFoundStatusFilter_, CB_SETCURSEL, 0, 0);
			RefreshLostFound();
			for (int i = 0; i < ListView_GetItemCount(lostFoundTable_); ++i)
			{
				LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = i;
				if (ListView_GetItem(lostFoundTable_, &item) && item.lParam >= 0 && static_cast<size_t>(item.lParam) < lostFoundRows_.size() && lostFoundRows_[item.lParam].itemId == task.relatedItemId)
				{
					ListView_SetItemState(lostFoundTable_, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
					ListView_EnsureVisible(lostFoundTable_, i, FALSE);
					LoadSelectedLostFound();
					break;
				}
			}
			if (task.type == L"Claim review")
			{
				for (int i = 0; i < ListView_GetItemCount(lostFoundClaimsTable_); ++i)
				{
					LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = i;
					if (ListView_GetItem(lostFoundClaimsTable_, &item) && item.lParam >= 0 && static_cast<size_t>(item.lParam) < lostFoundClaimRows_.size() && lostFoundClaimRows_[item.lParam].claimId == task.recordId)
					{
						ListView_SetItemState(lostFoundClaimsTable_, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
						ListView_EnsureVisible(lostFoundClaimsTable_, i, FALSE);
						SetWindowTextW(lostFoundClaimDescription_, lostFoundClaimRows_[item.lParam].claimDescription.c_str());
						SetWindowTextW(lostFoundClaimRemarks_, lostFoundClaimRows_[item.lParam].verificationRemarks.c_str());
						return;
					}
				}
			}
		}
	}

	void Application::OpenSelectedDashboardActivity()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin || !dashboardAdminActivity_) return;
		int rowIndex = ListView_GetNextItem(dashboardAdminActivity_, -1, LVNI_SELECTED);
		if (rowIndex < 0) return;
		LVITEMW selected{}; selected.mask = LVIF_PARAM; selected.iItem = rowIndex;
		if (!ListView_GetItem(dashboardAdminActivity_, &selected)) return;
		ShowActivityLogsPage();
		SetWindowTextW(activityUserSearch_, L""); SetWindowTextW(activityActionSearch_, L"");
		SetWindowTextW(activityDateFrom_, L""); SetWindowTextW(activityDateTo_, L"");
		for (int id : {IDC_ACTIVITY_ROLE_FILTER, IDC_ACTIVITY_MODULE_FILTER, IDC_ACTIVITY_SORT}) SendMessageW(GetDlgItem(window_, id), CB_SETCURSEL, 0, 0);
		RefreshActivityLogs();
		for (int i = 0; i < ListView_GetItemCount(activityLogsTable_); ++i)
		{
			LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = i;
			if (ListView_GetItem(activityLogsTable_, &item) && item.lParam == selected.lParam)
			{
				ListView_SetItemState(activityLogsTable_, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
				ListView_EnsureVisible(activityLogsTable_, i, FALSE);
				ShowSelectedActivityLog();
				return;
			}
		}
	}

	void Application::UpdateDashboardStats()
	{
		size_t total = db_.CountAll();
		if (total == 0) total = store_.Students().size();

		size_t activeCount = db_.CountActive();
		if (activeCount == 0 && total > 0)
		{
			for (const auto& s : store_.Students())
			{
				if (s.academicStatus != L"Inactive" && s.academicStatus != L"Graduated")
				{
					activeCount++;
				}
			}
		}

		SetDlgItemTextW(window_, IDC_DASH_STAT_TOTAL, std::to_wstring(total).c_str());
		SetDlgItemTextW(window_, IDC_DASH_STAT_ACTIVE, std::to_wstring(activeCount).c_str());

		if (hasCurrentAccount_)
		{
			std::wstring roleName = currentAccount_.role == Role::Admin ? L" (Admin)" :
				currentAccount_.role == Role::Teacher ? L" (Teacher)" :
				currentAccount_.role == Role::Registrar ? L" (Registrar)" : L" (Student)";
			std::wstring userRoleStr = currentAccount_.username + roleName;
			SetDlgItemTextW(window_, IDC_DASH_USER_INFO, userRoleStr.c_str());
		}
	}

	void Application::ShowDashboard(const Account& account)
	{
		currentAccount_ = account;
		hasCurrentAccount_ = true;
		UpdateDashboardStats();
		if (account.role == Role::Teacher)
		{
			ShowTeacherDashboardPage();
			return;
		}
		if (account.role == Role::Registrar)
		{
			ShowDocumentRequestsPage();
			return;
		}
		ShowPage(pageDashboard_);

		bool admin = account.role == Role::Admin;
		for (int id : std::initializer_list<int>{ 1403, 1404, 1420, IDC_DASH_STAT_TOTAL, 1421, 1422, IDC_DASH_STAT_ACTIVE, 1423, 1406, IDC_DASH_PROFILE_PREVIEW, IDC_DASH_PROFILE_BROWSE, IDC_DASH_PROFILE_REMOVE, 1424, 1405 })
			ShowWindow(GetDlgItem(window_, id), admin ? SW_HIDE : SW_SHOW);
		for (int id : { IDC_DASH_ADMIN_REFRESH, IDC_DASH_ADMIN_TASKS, IDC_DASH_ADMIN_ACTIVITY, IDC_DASH_ADMIN_TASKS_EMPTY, IDC_DASH_ADMIN_ACTIVITY_EMPTY, IDC_DASH_ADMIN_GREETING, IDC_DASH_ADMIN_DATE, IDC_DASH_ADMIN_TOTAL_STUDENTS, IDC_DASH_ADMIN_TOTAL_TEACHERS, IDC_DASH_ADMIN_ACTIVE_STUDENTS, IDC_DASH_ADMIN_ENROLLMENTS, IDC_DASH_ADMIN_DOC_PENDING, IDC_DASH_ADMIN_DOC_PROCESSING, IDC_DASH_ADMIN_DOC_READY, IDC_DASH_ADMIN_FOUND_AVAILABLE, IDC_DASH_ADMIN_CLAIMS_PENDING, IDC_DASH_ADMIN_ITEMS_CLAIMED, IDC_DASH_ADMIN_ATTEND_PRESENT, IDC_DASH_ADMIN_ATTEND_ABSENT, IDC_DASH_ADMIN_ATTEND_LATE, IDC_DASH_ADMIN_TITLE, IDC_DASH_ADMIN_SECTION_STAFF, IDC_DASH_ADMIN_SECTION_SERVICES, IDC_DASH_ADMIN_SECTION_ATTENDANCE, IDC_DASH_ADMIN_SECTION_TASKS, IDC_DASH_ADMIN_SECTION_ACTIVITY, IDC_DASH_ADMIN_LABEL_TOTAL_STUDENTS, IDC_DASH_ADMIN_LABEL_TOTAL_TEACHERS, IDC_DASH_ADMIN_LABEL_ACTIVE_STUDENTS, IDC_DASH_ADMIN_LABEL_ENROLLMENTS, IDC_DASH_ADMIN_LABEL_DOC_PENDING, IDC_DASH_ADMIN_LABEL_DOC_PROCESSING, IDC_DASH_ADMIN_LABEL_DOC_READY, IDC_DASH_ADMIN_LABEL_FOUND_AVAILABLE, IDC_DASH_ADMIN_LABEL_CLAIMS_PENDING, IDC_DASH_ADMIN_LABEL_ITEMS_CLAIMED, IDC_DASH_ADMIN_LABEL_ATTEND_PRESENT, IDC_DASH_ADMIN_LABEL_ATTEND_ABSENT, IDC_DASH_ADMIN_LABEL_ATTEND_LATE })
			ShowWindow(GetDlgItem(window_, id), admin ? SW_SHOW : SW_HIDE);
		SetWindowTextW(GetDlgItem(window_, IDC_NAV_PORTFOLIO), admin ? L"Portfolio Management" : L"My Portfolio");
		SetStaticText(window_, 1403, admin ? L"Admin Dashboard" : L"Student Dashboard");
		SetStaticText(window_, 1404, admin ? L"Welcome, administrator. Full academic and student records management access is enabled." : L"Welcome to your DFCAMCLP student dashboard.");

		if (admin)
		{
			SetStaticText(window_, 1405,
				L"Administrative Capabilities:\n"
				L"  • Student Records Management: Add, view, search, edit, and delete student records\n"
				L"  • Grade Management: Add, edit, delete subject grades, semester & year filters, automatic GWA\n"
				L"  • Academic Performance Analytics: Real-time GWA distribution, course & semester trends, institutional metrics\n"
				L"  • Academic Programs: BSIS, BSIT, BSCS, BA, HRM, Engineering, Education, Criminology, Nursing, FA\n"
				L"  • Local Text Files: Permanent storage at %LocalAppData%\\DFCAMCLP\\StudentRecordSystem\\data\n"
				L"  • Data Safety: Linked user accounts and academic grade history are protected against accidental deletion\n\n"
				L"Select 'Student Records', 'Grade Management', or 'Academic Analytics' from the left sidebar to manage institutional records.");
		}
		else
		{
			const StudentRecord* myRec = db_.FindById(account.linkedStudentId);
			if (!myRec) myRec = store_.FindStudent(account.linkedStudentId);

			std::wstring details = L"Your Linked Student Profile:\n";
			if (myRec)
			{
				details += L"  • Student ID: " + myRec->studentId + L"\n";
				details += L"  • Name: " + myRec->fullName + L"\n";
				details += L"  • Course / Program: " + myRec->program + L"\n";
				details += L"  • Year Level: " + myRec->yearLevel + L" (" + myRec->section + L")\n";
				details += L"  • Academic Status: " + myRec->academicStatus + L"\n";
				details += L"  • Email: " + myRec->email + L"\n";
			}
			else
			{
				details += L"  • Linked Student ID: " + account.linkedStudentId + L"\n";
			}

			if (!account.linkedStudentId.empty())
			{
				auto grades = db_.GetGrades(account.linkedStudentId);
				double totalUnits = 0.0;
				double gwa = db_.ComputeGWA(grades, totalUnits);
				if (totalUnits > 0.0)
				{
					wchar_t gwaBuf[64]{};
					swprintf_s(gwaBuf, L"  • Cumulative GWA: %.2f (%.1f Total Units)\n", gwa, totalUnits);
					details += gwaBuf;
				}
				else
				{
					details += L"  • Cumulative GWA: No grades recorded yet\n";
				}

				auto history = db_.GetStudentTermHistory(account.linkedStudentId);
				if (!history.empty())
				{
					details += L"\nAcademic Performance Trend:\n";
					double prevGwa = -1.0;
					for (const auto& term : history)
					{
						std::wstring trendStr = L"";
						if (prevGwa > 0.0)
						{
							if (term.termGwa < prevGwa - 0.005) trendStr = L" (▲ Improving)";
							else if (term.termGwa > prevGwa + 0.005) trendStr = L" (▼ Needs Attention)";
							else trendStr = L" (— Consistent)";
						}
						prevGwa = term.termGwa;

						wchar_t termBuf[160]{};
						swprintf_s(termBuf, L"    • %s (%s): Term GWA %.2f (%.1f units, %d subjects)%s\n",
							term.semester.c_str(), term.academicYear.c_str(), term.termGwa, term.termUnits, term.subjectCount, trendStr.c_str());
						details += termBuf;
					}
				}
			}

			details += L"\nSelect 'Grade Management' from the left sidebar to view your complete subject breakdown.";
			SetStaticText(window_, 1405, details);
		}

		UpdateDashboardStats();
		if (admin) RefreshAdminCommandCenter();

		selectedPicturePath_ = account.profilePicturePath;
		HWND profilePreview = GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW);
		if (selectedPicturePath_.empty()) SetDefaultPreview(profilePreview);
		else SetPreview(profilePreview, selectedPicturePath_);
	}

	bool Application::GetText(HWND parent, int controlId, std::wstring& value)
	{
		HWND control = GetDlgItem(parent, controlId);
		if (!control) return false;
		int length = GetWindowTextLengthW(control);
		value.assign(static_cast<size_t>(length) + 1, L'\0');
		GetWindowTextW(control, value.data(), length + 1);
		value.resize(length);
		return true;
	}

	void Application::HandleLogin()
	{
		std::wstring username, password;
		GetText(window_, IDC_LOGIN_USERNAME, username);
		GetText(window_, IDC_LOGIN_PASSWORD, password);
		if (username.empty() || password.empty())
		{
			MessageBoxW(window_, L"Enter both your username / Student ID and password.", L"Sign in", MB_ICONWARNING);
			return;
		}
		auto trimStr = [](std::wstring s) {
			while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
			while (!s.empty() && iswspace(s.back())) s.pop_back();
			return s;
		};
		username = trimStr(username);
		LoginResult result = store_.Authenticate(username, password);
		if (!result.success)
		{
			// Allow students to sign in using their Student ID
			std::wstring normInput = ToLower(username);
			for (const auto& a : store_.Accounts())
			{
				if (a.role == Role::Student && !a.linkedStudentId.empty() && ToLower(a.linkedStudentId) == normInput)
				{
					result = store_.Authenticate(a.username, password);
					break;
				}
			}
		}
		if (!result.success)
		{
			// Check if username was entered as a teacher email, full name, or employee ID
			std::wstring normInput = ToLower(username);
			for (const auto& t : db_.LoadAllTeachers())
			{
				std::wstring emailUser = t.email;
				size_t atPos = emailUser.find(L'@');
				if (atPos != std::wstring::npos) emailUser = emailUser.substr(0, atPos);

				if (ToLower(t.fullName) == normInput ||
					ToLower(t.email) == normInput ||
					ToLower(emailUser) == normInput ||
					(!t.employeeId.empty() && ToLower(t.employeeId) == normInput))
				{
					for (const auto& a : store_.Accounts())
					{
						if (a.accountId == t.teacherId)
						{
							result = store_.Authenticate(a.username, password);
							break;
						}
					}
					if (result.success) break;
				}
			}
		}
		if (!result.success)
		{
			std::wstring msg = result.message.empty() ? L"Incorrect Student ID / username or password." : result.message;
			if (msg == L"Incorrect username or password.")
			{
				msg = L"Incorrect Student ID / username or password.";
			}
			MessageBoxW(window_, msg.c_str(), L"Sign in failed", MB_ICONWARNING);
			return;
		}
		rememberMe_ = IsDlgButtonChecked(window_, IDC_LOGIN_REMEMBER) == BST_CHECKED;
		rememberUsername_ = rememberMe_ ? username : L"";
		RecordActivity(result.account, L"Successful login", L"Account");
		ShowDashboard(result.account);
	}

	void Application::HandleRegistration()
	{
		std::wstring studentId, fullName, username, password, confirm;
		GetText(window_, IDC_REG_STUDENT_ID, studentId);
		GetText(window_, IDC_REG_FULL_NAME, fullName);
		GetText(window_, IDC_REG_USERNAME, username);
		GetText(window_, IDC_REG_PASSWORD, password);
		GetText(window_, IDC_REG_CONFIRM, confirm);

		while (!studentId.empty() && iswspace(studentId.front())) studentId.erase(studentId.begin());
		while (!studentId.empty() && iswspace(studentId.back())) studentId.pop_back();
		while (!username.empty() && iswspace(username.front())) username.erase(username.begin());
		while (!username.empty() && iswspace(username.back())) username.pop_back();

		if (studentId.empty() || fullName.empty() || username.empty() || password.empty() || confirm.empty())
		{
			SetMessage(pageRegister_, L"All fields are required.", true);
			return;
		}
		const StudentRecord* student = db_.FindById(studentId);
		if (!student) student = store_.FindStudent(studentId);
		if (!student)
		{
			SetMessage(pageRegister_, L"Student ID was not found in the DFCAMCLP student records.", true);
			return;
		}
		if (store_.StudentHasAccount(student->studentId))
		{
			SetMessage(pageRegister_, L"This student already has an account.", true);
			return;
		}
		if (!IsValidUsername(username))
		{
			SetMessage(pageRegister_, L"Username must be 3-64 letters, numbers, dot, underscore or hyphen.", true);
			return;
		}
		if (store_.UsernameExists(username))
		{
			SetMessage(pageRegister_, L"That username is already in use.", true);
			return;
		}
		if (!IsValidPassword(password))
		{
			SetMessage(pageRegister_, L"Password must be 8+ characters with uppercase, lowercase and a number.", true);
			return;
		}
		if (password != confirm)
		{
			SetMessage(pageRegister_, L"Password and confirmation do not match.", true);
			return;
		}

		Account account;
		account.accountId = NewId();
		account.username = username;
		account.role = Role::Student;
		account.active = true;
		account.linkedStudentId = student->studentId;
		account.profilePicturePath = selectedPicturePath_;
		account.createdUtc = CurrentUtc();

		std::wstring error;
		if (!HashPassword(password, account.passwordSalt, account.passwordHash, error) ||
			!store_.AddAccount(account, error) ||
			!store_.Save(error))
		{
			SetMessage(pageRegister_, error.empty() ? L"Could not create the account." : error, true);
			return;
		}

		RecordActivity(account, L"Account registered", L"Account", L"Student ID: " + studentId);
		MessageBoxW(window_, L"Student account created. You can now sign in.", L"Registration complete", MB_ICONINFORMATION);
		ShowLoginPage();
	}

	void Application::HandleSetup()
	{
		std::wstring studentId, fullName, username, password, confirm;
		GetText(window_, IDC_SETUP_STUDENT_ID, studentId);
		GetText(window_, IDC_SETUP_FULL_NAME, fullName);
		GetText(window_, IDC_SETUP_ADMIN_USER, username);
		GetText(window_, IDC_SETUP_ADMIN_PASSWORD, password);
		GetText(window_, IDC_SETUP_ADMIN_CONFIRM, confirm);

		if (studentId.empty() || fullName.empty() || username.empty() || password.empty() || confirm.empty())
		{
			SetMessage(pageSetup_, L"All setup fields are required.", true);
			return;
		}
		if (!IsValidUsername(username) || store_.UsernameExists(username))
		{
			SetMessage(pageSetup_, L"Choose a valid, unused admin username.", true);
			return;
		}
		if (!IsValidPassword(password))
		{
			SetMessage(pageSetup_, L"Admin password must be 8+ characters with uppercase, lowercase and a number.", true);
			return;
		}
		if (password != confirm)
		{
			SetMessage(pageSetup_, L"Password and confirmation do not match.", true);
			return;
		}
		if (store_.FindStudent(studentId))
		{
			SetMessage(pageSetup_, L"That Student ID already exists.", true);
			return;
		}
		if (db_.FindById(studentId))
		{
			SetMessage(pageSetup_, L"That Student ID already exists in the academic database. Choose an unused Student ID to preserve existing records.", true);
			return;
		}

		std::wstring error;
		StudentRecord student{};
		student.studentId = studentId;
		student.fullName = fullName;
		size_t sp = fullName.find(L' ');
		if (sp != std::wstring::npos)
		{
			student.firstName = fullName.substr(0, sp);
			student.lastName = fullName.substr(sp + 1);
		}
		else
		{
			student.firstName = fullName;
		}
		student.program = L"BSIS";
		student.yearLevel = L"1st Year";
		student.academicStatus = L"Regular";
		student.enrollmentDate = CurrentDateIso();
		if (!store_.AddStudent(student, error))
		{
			SetMessage(pageSetup_, error, true);
			return;
		}

		Account account;
		account.accountId = NewId();
		account.username = username;
		account.role = Role::Admin;
		account.active = true;
		account.createdUtc = CurrentUtc();

		if (!HashPassword(password, account.passwordSalt, account.passwordHash, error))
		{
			std::wstring ignored;
			store_.DeleteStudent(student.studentId, ignored);
			SetMessage(pageSetup_, error.empty() ? L"Could not complete secure setup." : error, true);
			return;
		}
		if (!store_.AddAccount(account, error))
		{
			std::wstring ignored;
			store_.DeleteStudent(student.studentId, ignored);
			SetMessage(pageSetup_, error, true);
			return;
		}
		if (!db_.InsertOrReplace(student, error) || !store_.Save(error))
		{
			std::wstring rollbackError;
			store_.RemoveAccount(account.accountId, rollbackError);
			store_.DeleteStudent(student.studentId, rollbackError);
			db_.DeleteRecord(student.studentId, rollbackError);
			SetMessage(pageSetup_, error.empty() ? L"Could not complete secure setup." : error, true);
			return;
		}
		RecordActivity(account, L"Initial administrator setup completed", L"Account");
		RecordActivity(account, L"Student record added", L"Student Records", L"Student ID: " + student.studentId);

		MessageBoxW(window_, L"Secure setup complete. Sign in with the administrator account.", L"DFCAMCLP", MB_ICONINFORMATION);
		ShowLoginPage();
	}

	void Application::SetMessage(HWND page, const std::wstring& message, bool error)
	{
		HWND control = nullptr;
		std::pair<HWND*, HWND> search{ &control, page };
		EnumChildWindows(window_, [](HWND child, LPARAM parameter) -> BOOL
		{
			auto values = reinterpret_cast<std::pair<HWND*, HWND>*>(parameter);
			if (GetDlgCtrlID(child) == IDC_MESSAGE && static_cast<HWND>(GetPropW(child, L"DFCAMCLP_PAGE")) == values->second)
			{
				*values->first = child;
				return FALSE;
			}
			return TRUE;
		}, reinterpret_cast<LPARAM>(&search));
		if (control) SetWindowTextW(control, message.c_str());
	}

	void Application::HandleCommand(int controlId, int notificationCode, HWND)
	{
		if (controlId == IDC_TEACHER_SEARCH_EDIT && notificationCode == EN_CHANGE && teacherAssignTable_)
		{
			RefreshTeacherDashboard();
			return;
		}
		if (controlId == IDC_TEACHER_REQ_SUBJ_COMBO && notificationCode == CBN_SELCHANGE)
		{
			PopulateTeacherRequestStudents();
			return;
		}
		if (controlId == IDC_TEACHER_HIST_FILTER && notificationCode == CBN_SELCHANGE)
		{
			RefreshTeacherHistoryPage();
			return;
		}

		if (notificationCode != BN_CLICKED) return;

		switch (controlId)
		{
		case IDC_LOGIN_BUTTON:
			HandleLogin();
			break;
		case IDC_LOGIN_TOGGLE_PASS:
		{
			loginPasswordVisible_ = !loginPasswordVisible_;
			HWND passEdit = GetDlgItem(window_, IDC_LOGIN_PASSWORD);
			if (passEdit)
			{
				SendMessageW(passEdit, EM_SETPASSWORDCHAR, loginPasswordVisible_ ? 0 : static_cast<WPARAM>(L'\x25CF'), 0);
				InvalidateRect(passEdit, nullptr, TRUE);
				SetFocus(passEdit);
			}
			SetDlgItemTextW(window_, IDC_LOGIN_TOGGLE_PASS, loginPasswordVisible_ ? L"Hide" : L"Show");
			break;
		}
		case IDC_LOGIN_REGISTER:
			ShowRegistrationPage();
			break;
		case IDC_LOGIN_FORGOT:
			MessageBoxW(window_, L"For account security, password recovery must be handled by a DFCAMCLP administrator. Please contact your system administrator.", L"Forgot password", MB_ICONINFORMATION);
			break;
		case IDC_REG_SUBMIT:
			HandleRegistration();
			break;
		case IDC_REG_BACK:
			ShowLoginPage();
			break;
		case IDC_REG_BROWSE:
			ChooseProfilePicture(window_, GetDlgItem(window_, IDC_REG_PREVIEW));
			break;
		case IDC_REG_REMOVE:
			RemoveProfilePicture(GetDlgItem(window_, IDC_REG_PREVIEW));
			break;
		case IDC_SETUP_SUBMIT:
			HandleSetup();
			break;
		case IDC_DASH_LOGOUT:
			Logout();
			break;
		case IDC_DASH_ADMIN_REFRESH:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) RefreshAdminCommandCenter();
			break;
		case IDC_NAV_DASHBOARD:
			ShowDashboard(currentAccount_);
			break;
		case IDC_DASH_STUDENT_RECORDS:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowStudentRecordsPage();
			}
			else
			{
				MessageBoxW(window_, L"Access denied. Only administrators have access to Student Records management.", L"DFCAMCLP Security", MB_ICONWARNING);
			}
			break;
		case IDC_NAV_GRADES:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowAdminGradesPage();
			}
			else if (hasCurrentAccount_ && currentAccount_.role == Role::Student)
			{
				ShowStudentGradesPage();
			}
			break;
		case IDC_NAV_ANALYTICS:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowAcademicAnalyticsPage();
			}
			else
			{
				MessageBoxW(window_, L"Access denied. Only administrators have access to Academic Performance Analytics.", L"DFCAMCLP Security", MB_ICONWARNING);
			}
			break;
		case IDC_ANALYTICS_RESET_FILTERS:
			SendMessageW(GetDlgItem(window_, IDC_ANALYTICS_YEAR_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_ANALYTICS_SEM_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_ANALYTICS_COURSE_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_ANALYTICS_LEVEL_FILTER), CB_SETCURSEL, 0, 0);
			RefreshAnalyticsDashboard();
			break;
		case IDC_ANALYTICS_VIEW_STUDENT_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				HWND combo = GetDlgItem(window_, IDC_ANALYTICS_STUDENT_COMBO);
				int sel = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
				if (sel >= 0)
				{
					wchar_t buffer[256]{};
					SendMessageW(combo, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(buffer));
					std::wstring text = buffer;
					size_t pos = text.find(L" - ");
					std::wstring studentId = (pos != std::wstring::npos) ? text.substr(0, pos) : text;
					if (!studentId.empty())
					{
						ShowStudentAnalyticsDetail(studentId);
					}
				}
				else
				{
					MessageBoxW(window_, L"Please select a student from the dropdown list to view their individual performance details.", L"Select Student", MB_ICONINFORMATION);
				}
			}
			break;
		case IDC_GRADES_ADD_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowGradeForm(nullptr);
			}
			break;
		case IDC_GRADES_EDIT_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(gradesTable_, -1, LVNI_SELECTED);
				if (row < 0)
				{
					MessageBoxW(window_, L"Please select a subject grade from the table to edit.", L"Edit Grade", MB_ICONINFORMATION);
					break;
				}
				LVITEMW item{};
				item.mask = LVIF_PARAM;
				item.iItem = row;
				if (ListView_GetItem(gradesTable_, &item))
				{
					const GradeRecord* gr = db_.FindGradeById(static_cast<int64_t>(item.lParam));
					if (gr) ShowGradeForm(gr);
				}
			}
			break;
		case IDC_GRADES_DELETE_BTN:
			HandleGradeDelete();
			break;
		case IDC_GRADES_CLEAR_FILTERS:
			SendMessageW(GetDlgItem(window_, IDC_GRADES_SEM_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_GRADES_YEAR_FILTER), CB_SETCURSEL, 0, 0);
			RefreshAdminGradesTable();
			break;
		case IDC_GRADEFORM_SAVE:
		case IDC_GRADEFORM_SAVE_BOTTOM:
			HandleGradeSave();
			break;
		case IDC_GRADEFORM_CANCEL:
		case IDC_GRADEFORM_CANCEL_BOTTOM:
			ShowAdminGradesPage();
			break;
		case IDC_STUGRADES_CLEAR_FILTERS:
			SendMessageW(GetDlgItem(window_, IDC_STUGRADES_SEM_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_STUGRADES_YEAR_FILTER), CB_SETCURSEL, 0, 0);
			RefreshStudentGradesTable();
			break;
		case IDC_NAV_ATTENDANCE:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowAdminAttendancePage();
			}
			else if (hasCurrentAccount_ && currentAccount_.role == Role::Student)
			{
				ShowStudentAttendancePage();
			}
			break;
		case IDC_ATTEND_SEARCH_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) { RefreshAttendanceSummaryCards(); RefreshAttendanceTable(); }
			break;
		case IDC_ATTEND_CLEAR_SEARCH:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) { SetWindowTextW(GetDlgItem(window_, IDC_ATTEND_SEARCH), L""); RefreshAttendanceSummaryCards(); RefreshAttendanceTable(); }
			break;
		case IDC_ATTEND_RESET_FILTERS:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				SetWindowTextW(GetDlgItem(window_, IDC_ATTEND_SEARCH), L"");
				SetWindowTextW(GetDlgItem(window_, IDC_ATTEND_DATE_FILTER), L"All Dates");
				for (int id : { IDC_ATTEND_COURSE_FILTER, IDC_ATTEND_YEAR_FILTER, IDC_ATTEND_STATUS_FILTER }) SendMessageW(GetDlgItem(window_, id), CB_SETCURSEL, 0, 0);
				RefreshAttendanceSummaryCards(); RefreshAttendanceTable();
			}
			break;
		case IDC_ATTEND_ADD_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) ShowAttendanceForm(nullptr);
			break;
		case IDC_ATTEND_EDIT_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(attendTable_, -1, LVNI_SELECTED);
				if (row < 0) { MessageBoxW(window_, L"Select an attendance record to edit.", L"Attendance", MB_ICONINFORMATION); break; }
				LVITEMW selected{}; selected.mask = LVIF_PARAM; selected.iItem = row;
				if (ListView_GetItem(attendTable_, &selected))
				{
					auto records = db_.GetAttendance();
					auto found = std::find_if(records.begin(), records.end(), [&](const AttendanceRecord& r) { return r.attendanceId == static_cast<int64_t>(selected.lParam); });
					if (found != records.end()) ShowAttendanceForm(&*found);
					else MessageBoxW(window_, L"The selected attendance entry is no longer available.", L"Attendance", MB_ICONWARNING);
				}
			}
			break;
		case IDC_ATTEND_DELETE_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) HandleAttendanceDelete();
			break;
		case 5120:
		{
			SYSTEMTIME now{}; GetLocalTime(&now); wchar_t date[16]{};
			swprintf_s(date, L"%04d-%02d-%02d", now.wYear, now.wMonth, now.wDay);
			SetWindowTextW(GetDlgItem(window_, IDC_ATTENDFORM_DATE), date);
			break;
		}
		case 5121:
		case 5122:
		{
			SYSTEMTIME now{}; GetLocalTime(&now); wchar_t time[8]{};
			swprintf_s(time, L"%02d:%02d", now.wHour, now.wMinute);
			SetWindowTextW(GetDlgItem(window_, controlId == 5121 ? IDC_ATTENDFORM_TIMEIN : IDC_ATTENDFORM_TIMEOUT), time);
			break;
		}
		case IDC_ATTENDFORM_SAVE:
			HandleAttendanceSave();
			break;
		case IDC_ATTENDFORM_CANCEL:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) ShowAdminAttendancePage();
			break;
		case IDC_NAV_RANKING:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowAdminRankingPage();
			}
			else if (hasCurrentAccount_ && currentAccount_.role == Role::Student)
			{
				ShowStudentRankingPage();
			}
			break;
		case IDC_NAV_REPORTS:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowAdminReportCardPage();
			}
			else if (hasCurrentAccount_ && currentAccount_.role == Role::Student)
			{
				ShowStudentReportCardPage();
			}
			break;
		case IDC_NAV_DIGITAL_ID:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) ShowAdminDigitalIdPage();
			else if (hasCurrentAccount_ && currentAccount_.role == Role::Student) ShowStudentDigitalIdPage();
			else ShowLoginPage();
			break;
		case IDC_NAV_PORTFOLIO:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) ShowAdminPortfolioPage();
			else if (hasCurrentAccount_ && currentAccount_.role == Role::Student) ShowStudentPortfolioPage();
			else ShowLoginPage();
			break;
		case IDC_NAV_ACTIVITY_LOGS:
			ShowActivityLogsPage();
			break;
		case IDC_NAV_TEACHER_DASHBOARD:
		case IDC_TEACHER_NAV_DASHBOARD:
		case IDC_TEACHER_NAV_ASSIGNED:
			ShowTeacherDashboardPage();
			break;
		case IDC_TEACHER_NAV_REQUESTS:
			ShowTeacherRequestsPage();
			break;
		case IDC_TEACHER_NAV_HISTORY:
			ShowTeacherHistoryPage();
			break;
		case IDC_TEACHER_NAV_PROFILE:
			ShowTeacherProfilePage();
			break;
		case IDC_TEACHER_PROF_CHANGEPASS_BTN:
			ShowTeacherChangePassPage();
			break;
		case IDC_TEACHER_PROF_BACK_BTN:
			ShowTeacherDashboardPage();
			break;
		case IDC_TEACHER_REQ_OPEN_SUBJ_BTN:
		{
			HWND subjCombo = GetDlgItem(window_, IDC_TEACHER_REQ_SUBJ_COMBO);
			int sel = subjCombo ? static_cast<int>(SendMessageW(subjCombo, CB_GETCURSEL, 0, 0)) : -1;
			if (sel >= 0 && sel < static_cast<int>(teacherCurrentAssignments_.size()))
			{
				ShowTeacherStudentsPage(teacherCurrentAssignments_[sel]);
			}
			else
			{
				MessageBoxW(window_, L"Please select an assigned subject first.", L"Grade Requests", MB_ICONINFORMATION);
			}
			break;
		}
		case IDC_TEACHER_MANAGE_GRADES_BTN:
			if (!teacherActiveAssignment_.subjectCode.empty())
			{
				ShowTeacherStudentsPage(teacherActiveAssignment_);
			}
			else
			{
				MessageBoxW(window_, L"Please select an assigned subject from the table first.", L"Manage Grades", MB_ICONINFORMATION);
			}
			break;
		case IDC_TEACHER_MANAGE_SUBJ_BTN:
			MessageBoxW(window_, L"Teacher subject assignments are configured by System Administrators.\nTo add or modify your assigned subjects, please request your Admin to update your assignments in Teacher Management.", L"Subject Assignments", MB_ICONINFORMATION);
			break;
		case IDC_TEACHER_STUDENTS_BACK_BTN:
			ShowTeacherDashboardPage();
			break;
		case IDC_TEACHER_STUDENT_SUBMIT_REQ:
			HandleTeacherGradeRequestSubmitFromEnrolled();
			break;
		case IDC_TEACHER_NAV_CHANGE_PASS:
			ShowTeacherChangePassPage();
			break;
		case IDC_TEACHER_CHANGEPASS_SAVE:
			HandleTeacherChangePassword();
			break;
		case IDC_TEACHER_CHANGEPASS_CANCEL:
			ShowTeacherDashboardPage();
			break;
		case IDC_NAV_TEACHER_MANAGEMENT:
			ShowTeacherManagementPage();
			break;
		case IDC_NAV_APPROVAL_REQUESTS:
			ShowAdminApprovalPage();
			break;
		case IDC_NAV_DOCUMENT_REQUESTS:
			ShowDocumentRequestsPage();
			break;
		case IDC_NAV_LOST_FOUND:
			ShowLostFoundPage();
			break;
		case IDC_DOCREQ_SUBMIT:
			SubmitDocumentRequest();
			break;
		case IDC_DOCREQ_UPDATE:
			SaveDocumentRequestReview();
			break;
		case IDC_DOCREQ_CLEAR_FILTERS:
			if (hasCurrentAccount_ && (currentAccount_.role == Role::Admin || currentAccount_.role == Role::Registrar))
			{
				SetWindowTextW(documentRequestSearch_, L"");
				SendMessageW(documentRequestTypeFilter_, CB_SETCURSEL, 0, 0);
				SendMessageW(documentRequestStatusFilter_, CB_SETCURSEL, 0, 0);
				RefreshDocumentRequests();
			}
			break;
		case IDC_LF_SUBMIT: SubmitLostFoundReport(); break;
		case IDC_LF_BROWSE: BrowseLostFoundPhoto(); break;
		case IDC_LF_CLAIM: SubmitLostFoundClaim(); break;
		case IDC_LF_SAVE: SaveLostFoundItem(); break;
		case IDC_LF_APPROVE: ReviewLostFoundClaim(true); break;
		case IDC_LF_REJECT: ReviewLostFoundClaim(false); break;
		case IDC_LF_ARCHIVE: ArchiveLostFoundItem(); break;
		case IDC_LF_OPEN_PHOTO: OpenLostFoundPhoto(); break;
		case IDC_TEACHER_SUBMIT_REQ_BTN:
			HandleTeacherRequestPageSubmit();
			break;
		case IDC_ADMIN_REQ_APPROVE_BTN:
			HandleAdminRequestDecision(true);
			break;
		case IDC_ADMIN_REQ_REJECT_BTN:
			HandleAdminRequestDecision(false);
			break;
		case IDC_TEACHER_ADD_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				std::wstring u = L"teacher_" + std::to_wstring(GetTickCount64() % 10000);
				std::wstring p = L"TeacherPass123!";
				std::wstring salt, hash, err;
				if (HashPassword(p, salt, hash, err))
				{
					Account acc;
					acc.accountId = NewId();
					acc.username = u;
					acc.passwordSalt = salt;
					acc.passwordHash = hash;
					acc.role = Role::Teacher;
					acc.active = true;
					acc.createdUtc = CurrentUtc();
					store_.AddAccount(acc, err);

					TeacherProfileRecord prof;
					prof.teacherId = acc.accountId;
					prof.fullName = L"Prof. " + u;
					prof.email = u + L"@dfcamclp.edu.ph";
					prof.department = L"Computer Studies";
					prof.status = L"Active";
					db_.AddOrUpdateTeacher(prof, err);
					RecordActivity(currentAccount_, L"Created Teacher Account", L"Teacher Management", L"Username: " + u);
					RefreshTeacherManagement();
					MessageBoxW(window_, (L"Created teacher account:\nUsername: " + u + L"\nPassword: " + p).c_str(), L"Teacher Created", MB_ICONINFORMATION);
				}
			}
			break;
		case IDC_TEACHER_STATUS_TOGGLE:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(teacherListTable_, -1, LVNI_SELECTED);
				if (row >= 0)
				{
					wchar_t tId[64]{};
					ListView_GetItemText(teacherListTable_, row, 0, tId, 64);
					const auto* t = db_.FindTeacherById(tId);
					if (t)
					{
						TeacherProfileRecord mod = *t;
						mod.status = (mod.status == L"Active" ? L"Inactive" : L"Active");
						std::wstring err;
						db_.AddOrUpdateTeacher(mod, err);

						// Also update account active state in AccountStore
						for (const auto& a : store_.Accounts())
						{
							if (a.accountId == mod.teacherId)
							{
								Account updatedAcc = a;
								updatedAcc.active = (mod.status == L"Active");
								store_.UpdateAccount(updatedAcc, err);
								break;
							}
						}

						RecordActivity(currentAccount_, L"Toggled Teacher Status", L"Teacher Management", L"Teacher ID: " + mod.teacherId + L" Status: " + mod.status);
						RefreshTeacherManagement();
					}
				}
				else
				{
					MessageBoxW(window_, L"Please select a teacher from the table.", L"Select Teacher", MB_ICONINFORMATION);
				}
			}
			break;
		case IDC_TEACHER_VIEW_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(teacherListTable_, -1, LVNI_SELECTED);
				if (row >= 0)
				{
					wchar_t tId[64]{};
					ListView_GetItemText(teacherListTable_, row, 0, tId, 64);
					ShowTeacherFormPage(tId, false);
				}
				else
				{
					MessageBoxW(window_, L"Please select a teacher from the table to view.", L"Select Teacher", MB_ICONINFORMATION);
				}
			}
			break;
		case IDC_TEACHER_EDIT_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(teacherListTable_, -1, LVNI_SELECTED);
				if (row >= 0)
				{
					wchar_t tId[64]{};
					ListView_GetItemText(teacherListTable_, row, 0, tId, 64);
					ShowTeacherFormPage(tId, true);
				}
				else
				{
					MessageBoxW(window_, L"Please select a teacher from the table to edit.", L"Select Teacher", MB_ICONINFORMATION);
				}
			}
			break;
		case IDC_TEACHER_RESET_PASS_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				HandleTeacherPasswordReset();
			}
			break;
		case IDC_TEACHER_FORM_SAVE_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				HandleTeacherSave();
			}
			break;
		case IDC_TEACHER_FORM_CANCEL_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowTeacherManagementPage();
			}
			break;
		case IDC_TEACHER_ASSIGN_ADD_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin && !selectedTeacherId_.empty())
			{
				wchar_t subjBuf[64]{}, secBuf[64]{}, ayBuf[64]{}, semBuf[64]{};
				GetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SUBJ, subjBuf, 64);
				GetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SEC, secBuf, 64);
				GetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_AY, ayBuf, 64);
				HWND semCombo = GetDlgItem(window_, IDC_TEACHER_ASSIGN_ADD_SEM);
				int semSel = semCombo ? static_cast<int>(SendMessageW(semCombo, CB_GETCURSEL, 0, 0)) : 0;
				if (semCombo && semSel >= 0) SendMessageW(semCombo, CB_GETLBTEXT, semSel, reinterpret_cast<LPARAM>(semBuf));
				if (wcslen(subjBuf) == 0 || wcslen(secBuf) == 0)
				{
					MessageBoxW(window_, L"Please enter both a Subject Code and a Section.", L"Input Error", MB_ICONWARNING);
				}
				else
				{
					TeacherAssignmentRecord asg;
					asg.teacherId = selectedTeacherId_;
					asg.subjectCode = subjBuf;
					asg.section = secBuf;
					asg.academicYear = wcslen(ayBuf) > 0 ? ayBuf : L"2026-2027";
					asg.semester = wcslen(semBuf) > 0 ? semBuf : L"1st Semester";
					std::wstring err;
					if (db_.AddTeacherAssignment(asg, err))
					{
						RecordActivity(currentAccount_, L"Added Teacher Assignment", L"Teacher Management", L"Subject: " + std::wstring(subjBuf) + L" Section: " + std::wstring(secBuf));
						SetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SUBJ, L"");
						SetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SEC, L"");
						RefreshTeacherFormAssignments();
					}
					else
					{
						MessageBoxW(window_, err.c_str(), L"Assignment Notice", MB_ICONWARNING);
					}
				}
			}
			break;
		case IDC_TEACHER_ASSIGN_EDIT_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin && !selectedTeacherId_.empty() && teacherFormAssignTable_)
			{
				int row = ListView_GetNextItem(teacherFormAssignTable_, -1, LVNI_SELECTED);
				if (row < 0)
				{
					MessageBoxW(window_, L"Please select an assignment from the table to update.", L"Edit Assignment", MB_ICONINFORMATION);
					break;
				}
				wchar_t idBuf[32]{}, subjBuf[64]{}, secBuf[64]{}, ayBuf[64]{}, semBuf[64]{};
				ListView_GetItemText(teacherFormAssignTable_, row, 0, idBuf, 32);
				GetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SUBJ, subjBuf, 64);
				GetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SEC, secBuf, 64);
				GetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_AY, ayBuf, 64);
				HWND semCombo = GetDlgItem(window_, IDC_TEACHER_ASSIGN_ADD_SEM);
				int semSel = semCombo ? static_cast<int>(SendMessageW(semCombo, CB_GETCURSEL, 0, 0)) : 0;
				if (semCombo && semSel >= 0) SendMessageW(semCombo, CB_GETLBTEXT, semSel, reinterpret_cast<LPARAM>(semBuf));
				if (wcslen(subjBuf) == 0 || wcslen(secBuf) == 0)
				{
					MessageBoxW(window_, L"Please enter Subject Code and Section to update.", L"Input Error", MB_ICONWARNING);
					break;
				}
				TeacherAssignmentRecord asg;
				asg.assignmentId = _wtoi64(idBuf);
				asg.teacherId = selectedTeacherId_;
				asg.subjectCode = subjBuf;
				asg.section = secBuf;
				asg.academicYear = wcslen(ayBuf) > 0 ? ayBuf : L"2026-2027";
				asg.semester = wcslen(semBuf) > 0 ? semBuf : L"1st Semester";
				std::wstring err;
				if (db_.UpdateTeacherAssignment(asg, err))
				{
					RecordActivity(currentAccount_, L"Updated Teacher Assignment", L"Teacher Management", L"Assignment ID: " + std::wstring(idBuf));
					RefreshTeacherFormAssignments();
					MessageBoxW(window_, L"Assignment updated successfully.", L"Updated", MB_ICONINFORMATION);
				}
				else
				{
					MessageBoxW(window_, err.c_str(), L"Assignment Error", MB_ICONWARNING);
				}
			}
			break;
		case IDC_TEACHER_ASSIGN_DEL_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin && teacherFormAssignTable_)
			{
				int row = ListView_GetNextItem(teacherFormAssignTable_, -1, LVNI_SELECTED);
				if (row >= 0)
				{
					wchar_t idBuf[64]{};
					ListView_GetItemText(teacherFormAssignTable_, row, 0, idBuf, 64);
					int64_t asgId = _wtoi(idBuf);
					std::wstring err;
					if (db_.DeleteTeacherAssignment(asgId, err))
					{
						RecordActivity(currentAccount_, L"Removed Teacher Assignment", L"Teacher Management", L"Assignment ID: " + std::wstring(idBuf));
						RefreshTeacherFormAssignments();
					}
					else
					{
						MessageBoxW(window_, err.c_str(), L"Error Removing Assignment", MB_ICONERROR);
					}
				}
				else
				{
					MessageBoxW(window_, L"Please select an assignment from the list to remove.", L"Select Assignment", MB_ICONINFORMATION);
				}
			}
			break;
		case IDC_TEACHER_ASSIGN_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(teacherListTable_, -1, LVNI_SELECTED);
				if (row >= 0)
				{
					wchar_t tId[64]{};
					ListView_GetItemText(teacherListTable_, row, 0, tId, 64);
					ShowTeacherFormPage(tId, true);
				}
				else
				{
					MessageBoxW(window_, L"Select a teacher from the table first.", L"Teacher Assignment", MB_ICONINFORMATION);
				}
			}
			break;
		case IDC_ACTIVITY_APPLY:
			RefreshActivityLogs();
			break;
		case IDC_ACTIVITY_CLEAR:
			SetWindowTextW(GetDlgItem(window_, IDC_ACTIVITY_USER_SEARCH), L"");
			SetWindowTextW(GetDlgItem(window_, IDC_ACTIVITY_ACTION_SEARCH), L"");
			SetWindowTextW(GetDlgItem(window_, IDC_ACTIVITY_DATE_FROM), L"");
			SetWindowTextW(GetDlgItem(window_, IDC_ACTIVITY_DATE_TO), L"");
			SendMessageW(GetDlgItem(window_, IDC_ACTIVITY_ROLE_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_ACTIVITY_MODULE_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_ACTIVITY_SORT), CB_SETCURSEL, 0, 0);
			RefreshActivityLogs();
			break;
		case IDC_PORTFOLIO_ACHIEVEMENT_ADD:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) ShowAchievementForm(nullptr);
			break;
		case IDC_PORTFOLIO_ACHIEVEMENT_EDIT:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(adminPortfolioView_.achievementsTable, -1, LVNI_SELECTED);
				if (row < 0) { MessageBoxW(window_, L"Select an achievement to edit.", L"Achievement", MB_ICONINFORMATION); break; }
				LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = row;
				if (ListView_GetItem(adminPortfolioView_.achievementsTable, &item))
				{
					auto achievements = db_.GetAchievements(portfolioSelectedStudentId_);
					auto it = std::find_if(achievements.begin(), achievements.end(), [&](const AchievementRecord& a) { return a.achievementId == static_cast<int64_t>(item.lParam); });
					if (it != achievements.end()) ShowAchievementForm(&*it);
				}
			}
			break;
		case IDC_PORTFOLIO_ACHIEVEMENT_DELETE:
			DeleteSelectedAchievement();
			break;
		case IDC_PORTFOLIO_ACHIEVEMENT_SAVE:
			SaveAchievementForm();
			break;
		case IDC_PORTFOLIO_ACHIEVEMENT_CANCEL:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) { ShowPage(pageAdminPortfolio_); RefreshPortfolioView(adminPortfolioView_, portfolioSelectedStudentId_); }
			break;
		case IDC_ID_GENERATE:
			GenerateSelectedDigitalId();
			break;
		case IDC_ID_STATUS_TOGGLE:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin && !digitalIdSelectedStudentId_.empty())
			{
				DigitalStudentIdRecord id; std::wstring error;
				if (!db_.GetDigitalStudentId(digitalIdSelectedStudentId_, id)) MessageBoxW(window_, L"Generate an ID before changing its status.", L"Digital Student ID", MB_ICONINFORMATION);
				else if (db_.SetDigitalStudentIdStatus(digitalIdSelectedStudentId_, id.status == L"Active" ? L"Inactive" : L"Active", error)) { RecordActivity(currentAccount_, L"Digital Student ID status updated", L"Digital Student ID", L"Student ID: " + digitalIdSelectedStudentId_); RefreshDigitalIdTable(); PreviewSelectedDigitalId(); }
				else MessageBoxW(window_, error.c_str(), L"Digital Student ID", MB_ICONERROR);
			}
			break;
		case IDC_ID_SAVE:
			SaveCurrentDigitalId(false);
			break;
		case IDC_ID_OPEN:
			OpenDigitalIdImage();
			break;
		case IDC_ID_VERIFY_BUTTON:
			ValidateDigitalIdInput();
			break;
		case IDC_MY_ID_SAVE:
			SaveCurrentDigitalId(true);
			break;
		case IDC_MY_ID_PRINT:
			PrintMyDigitalId();
			break;
		case IDC_RC_SEARCH_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
				RefreshAdminReportCardTable();
			break;
		case IDC_RC_CLEAR_SEARCH:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				SetWindowTextW(GetDlgItem(window_, IDC_RC_SEARCH), L"");
				RefreshAdminReportCardTable();
			}
			break;
		case IDC_RC_CLEAR_FILTERS:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				SendMessageW(GetDlgItem(window_, IDC_RC_COURSE_FILTER), CB_SETCURSEL, 0, 0);
				SendMessageW(GetDlgItem(window_, IDC_RC_YEAR_FILTER), CB_SETCURSEL, 0, 0);
				SendMessageW(GetDlgItem(window_, IDC_RC_SEM_FILTER), CB_SETCURSEL, 0, 0);
				SendMessageW(GetDlgItem(window_, IDC_RC_ACADYEAR_FILTER), CB_SETCURSEL, 0, 0);
				SetWindowTextW(GetDlgItem(window_, IDC_RC_SEARCH), L"");
				RefreshAdminReportCardTable();
			}
			break;
		case IDC_RC_PREVIEW_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(rcTable_, -1, LVNI_SELECTED);
				if (row < 0)
				{
					MessageBoxW(window_, L"Please select a student from the table to preview their report card.", L"Select Student", MB_ICONINFORMATION);
					break;
				}
				wchar_t idBuf[128]{};
				ListView_GetItemText(rcTable_, row, 0, idBuf, 128);
				rcSelectedStudentId_ = idBuf;

				std::wstring sem = AppComboText(window_, IDC_RC_SEM_FILTER);
				std::wstring acadYr = AppComboText(window_, IDC_RC_ACADYEAR_FILTER);
				auto data = BuildReportCardData(rcSelectedStudentId_, sem, acadYr);
				ShowReportCardPreview(data);
			}
			break;
		case 8099:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowWindow(rcPreviewPanel_, SW_HIDE); ShowWindow(rcPreviewClose_, SW_HIDE);
				for (int id : { IDC_RC_TABLE, IDC_RC_PREVIEW_BTN, IDC_RC_GENERATE_PDF_BTN, IDC_RC_OPEN_PDF_BTN }) ShowWindow(GetDlgItem(window_, id), SW_SHOW);
				RefreshAdminReportCardTable();
			}
			break;
		case IDC_RC_GENERATE_PDF_BTN:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(rcTable_, -1, LVNI_SELECTED);
				if (row < 0)
				{
					MessageBoxW(window_, L"Please select a student from the table to generate a report card PDF.", L"Select Student", MB_ICONINFORMATION);
					break;
				}
				wchar_t idBuf[128]{};
				ListView_GetItemText(rcTable_, row, 0, idBuf, 128);
				rcSelectedStudentId_ = idBuf;

				std::wstring sem = AppComboText(window_, IDC_RC_SEM_FILTER);
				std::wstring acadYr = AppComboText(window_, IDC_RC_ACADYEAR_FILTER);
				auto data = BuildReportCardData(rcSelectedStudentId_, sem, acadYr);
				if (GenerateReportCardPDF(data, window_))
				{
					RefreshAdminReportCardTable();
				}
			}
			break;
		case IDC_RC_OPEN_PDF_BTN:
			if (!lastPdfPath_.empty())
			{
				ShellExecuteW(window_, L"open", lastPdfPath_.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
			}
			else
			{
				MessageBoxW(window_, L"No PDF has been generated yet.", L"Open PDF", MB_ICONINFORMATION);
			}
			break;
		case IDC_SRC_CLEAR_FILTERS:
			if (hasCurrentAccount_)
			{
				SendMessageW(GetDlgItem(window_, IDC_SRC_SEM_FILTER), CB_SETCURSEL, 0, 0);
				SendMessageW(GetDlgItem(window_, IDC_SRC_ACADYEAR_FILTER), CB_SETCURSEL, 0, 0);
				RefreshStudentReportCardTable();
			}
			break;
		case IDC_SRC_GENERATE_PDF_BTN:
			if (hasCurrentAccount_)
			{
				std::wstring studentId = currentAccount_.linkedStudentId;
				if (studentId.empty())
				{
					MessageBoxW(window_, L"Your account is not linked to a verified student record.", L"Report Card", MB_ICONWARNING);
					break;
				}
				std::wstring sem = AppComboText(window_, IDC_SRC_SEM_FILTER);
				std::wstring acadYr = AppComboText(window_, IDC_SRC_ACADYEAR_FILTER);
				auto data = BuildReportCardData(studentId, sem, acadYr);
				GenerateReportCardPDF(data, window_);
			}
			break;
		case IDC_SRC_OPEN_PDF_BTN:
			if (!lastPdfPath_.empty())
			{
				ShellExecuteW(window_, L"open", lastPdfPath_.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
			}
			else
			{
				MessageBoxW(window_, L"No PDF has been generated yet.", L"Open PDF", MB_ICONINFORMATION);
			}
			break;
		case IDC_DASH_PROFILE_BROWSE:
			if (hasCurrentAccount_)
			{
				std::wstring previousPath = currentAccount_.profilePicturePath;
				if (ChooseProfilePicture(window_, GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW)))
				{
					std::wstring savedPath = selectedPicturePath_;
					std::wstring accountStorePath = store_.Path();
					size_t slash = accountStorePath.find_last_of(L"\\/");
					std::wstring pictureFolder = slash == std::wstring::npos ? L"" : accountStorePath.substr(0, slash) + L"\\ProfilePictures";
					size_t dot = savedPath.find_last_of(L'.');
					size_t separator = savedPath.find_last_of(L"\\/");
					std::wstring extension = dot != std::wstring::npos && (separator == std::wstring::npos || dot > separator) ? savedPath.substr(dot) : L"";
					if (!pictureFolder.empty() && (_wcsicmp(extension.c_str(), L".jpg") == 0 || _wcsicmp(extension.c_str(), L".jpeg") == 0 || _wcsicmp(extension.c_str(), L".png") == 0))
					{
						CreateDirectoryW(pictureFolder.c_str(), nullptr);
						std::wstring persistentPath = pictureFolder + L"\\" + currentAccount_.accountId + extension;
						if (_wcsicmp(savedPath.c_str(), persistentPath.c_str()) != 0)
						{
							if (!CopyFileW(savedPath.c_str(), persistentPath.c_str(), FALSE))
							{
								selectedPicturePath_ = previousPath;
								if (previousPath.empty()) SetDefaultPreview(GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW));
								else SetPreview(GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW), previousPath);
								MessageBoxW(window_, L"The selected picture could not be saved in your account storage. Check that the file is accessible and try again.", L"Profile Picture", MB_ICONERROR);
								break;
							}
						}
						savedPath = persistentPath;
					}
					Account updated = currentAccount_;
					updated.profilePicturePath = savedPath;
					std::wstring error;
					if (store_.UpdateAccount(updated, error))
					{
						currentAccount_ = updated;
						selectedPicturePath_ = savedPath;
						SetPreview(GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW), savedPath);
						RecordActivity(currentAccount_, L"Account profile updated", L"Account", L"Profile picture changed");
						MessageBoxW(window_, L"Your profile picture was updated and saved.", L"Profile Picture", MB_ICONINFORMATION);
					}
					else
					{
						selectedPicturePath_ = previousPath;
						if (previousPath.empty()) SetDefaultPreview(GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW));
						else SetPreview(GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW), previousPath);
						MessageBoxW(window_, error.c_str(), L"Profile Picture", MB_ICONERROR);
					}
				}
			}
			break;
		case IDC_DASH_PROFILE_REMOVE:
			if (hasCurrentAccount_)
			{
				Account updated = currentAccount_;
				updated.profilePicturePath.clear();
				std::wstring error;
				if (store_.UpdateAccount(updated, error))
				{
					currentAccount_ = updated; selectedPicturePath_.clear();
					SetDefaultPreview(GetDlgItem(window_, IDC_DASH_PROFILE_PREVIEW));
					RecordActivity(currentAccount_, L"Account profile updated", L"Account", L"Profile picture removed");
				}
				else MessageBoxW(window_, error.c_str(), L"Profile Picture", MB_ICONERROR);
			}
			break;
		case IDC_RECORDS_BACK:
			ShowDashboard(currentAccount_);
			break;
		case IDC_RECORDS_ADD:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				ShowStudentForm(nullptr);
			}
			break;
		case IDC_RECORDS_EDIT:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(recordsTable_, -1, LVNI_SELECTED);
				if (row < 0)
				{
					MessageBoxW(window_, L"Please select a student record from the table to edit.", L"Edit Student", MB_ICONINFORMATION);
					break;
				}
				wchar_t id[128]{};
				ListView_GetItemText(recordsTable_, row, 0, id, 128);
				const StudentRecord* student = db_.FindById(id);
				if (!student) student = store_.FindStudent(id);
				if (student)
				{
					ShowStudentForm(student);
				}
			}
			break;
		case IDC_RECORDS_DELETE:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				int row = ListView_GetNextItem(recordsTable_, -1, LVNI_SELECTED);
				if (row < 0)
				{
					MessageBoxW(window_, L"Please select a student record from the table to delete.", L"Delete Student", MB_ICONINFORMATION);
					break;
				}
				wchar_t id[128]{};
				ListView_GetItemText(recordsTable_, row, 0, id, 128);
				const StudentRecord* student = db_.FindById(id);
				if (!student) student = store_.FindStudent(id);
				if (!student)
				{
					MessageBoxW(window_, L"The selected student record is no longer available.", L"Delete Student", MB_ICONWARNING);
					break;
				}
				if (!store_.FindStudent(id))
				{
					std::wstring syncError;
					if (!store_.AddStudent(*student, syncError) || !store_.Save(syncError))
					{
						MessageBoxW(window_, syncError.c_str(), L"Student Record", MB_ICONERROR);
						break;
					}
					student = store_.FindStudent(id);
				}

				if (store_.HasLinkedAccount(id))
				{
					std::wstring msg = L"Cannot delete student record for " + (student ? student->fullName : id) + L" (ID: " + id + L").\n\n"
						L"This student has a linked user account. To preserve account and academic history integrity, "
						L"please edit the student and set their Academic Status to 'Inactive' instead of deleting.";
					MessageBoxW(window_, msg.c_str(), L"Deletion Blocked", MB_ICONWARNING);
					break;
				}

				if (db_.HasGrades(id))
				{
					std::wstring msg = L"Cannot delete student record for " + (student ? student->fullName : id) + L" (ID: " + id + L").\n\n"
						L"This student has linked academic subject grades. To preserve academic history and institutional record integrity, "
						L"please edit the student and set their Academic Status to 'Inactive' instead of deleting.";
					MessageBoxW(window_, msg.c_str(), L"Deletion Blocked", MB_ICONWARNING);
					break;
				}
				DigitalStudentIdRecord existingDigitalId;
				if (!db_.GetAttendance(id).empty() || !db_.GetAchievements(id).empty() || db_.GetDigitalStudentId(id, existingDigitalId))
				{
					MessageBoxW(window_, L"This student has linked attendance, portfolio, or Digital Student ID history. Change the student's status to Inactive to preserve those records.", L"Deletion Blocked", MB_ICONWARNING);
					break;
				}

				std::wstring prompt = L"Are you sure you want to permanently delete the following student record?\n\n"
					L"  Name: " + (student ? student->fullName : id) + L"\n"
					L"  Student ID: " + id + L"\n"
					L"  Course / Year: " + (student ? student->program : L"") + L" (" + (student ? student->yearLevel : L"") + L")\n\n"
					L"This action cannot be undone.";

				if (MessageBoxW(window_, prompt.c_str(), L"Confirm Student Deletion", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
				{
					std::wstring error;
					StudentRecord backup = *student;
					if (!db_.DeleteRecord(id, error))
					{
						MessageBoxW(window_, error.c_str(), L"Delete Failed", MB_ICONERROR);
					}
					else
					{
						bool removed = store_.DeleteStudent(id, error);
						bool saved = removed && store_.Save(error);
						if (!saved)
						{
							std::wstring storeRestoreError;
							if (removed)
							{
								store_.AddStudent(backup, storeRestoreError);
								std::wstring saveRestoreError;
								if (!store_.Save(saveRestoreError) && storeRestoreError.empty()) storeRestoreError = saveRestoreError;
							}
							std::wstring dbRestoreError;
							db_.InsertOrReplace(backup, dbRestoreError);
							if (!storeRestoreError.empty()) error += L"\nAccount-store restore also failed: " + storeRestoreError;
							if (!dbRestoreError.empty()) error += L"\nDatabase restore also failed: " + dbRestoreError;
							MessageBoxW(window_, error.c_str(), L"Delete Failed", MB_ICONERROR);
						}
						else
						{
							RecordActivity(currentAccount_, L"Student record deleted", L"Student Records", L"Student ID: " + std::wstring(id));
							RefreshStudentTable();
							UpdateDashboardStats();
						}
					}
				}
			}
			break;
		case IDC_RECORDS_CLEAR_FILTERS:
			SetWindowTextW(GetDlgItem(window_, IDC_RECORDS_SEARCH), L"");
			SendMessageW(GetDlgItem(window_, IDC_RECORDS_PROGRAM_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_RECORDS_YEAR_FILTER), CB_SETCURSEL, 0, 0);
			SendMessageW(GetDlgItem(window_, IDC_RECORDS_STATUS_FILTER), CB_SETCURSEL, 0, 0);
			RefreshStudentTable();
			break;
		case IDC_FORM_SAVE:
		case IDC_FORM_SAVE_BOTTOM:
			if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
			{
				StudentRecord student;
				std::wstring error;
				if (!ReadStudentForm(student, error))
				{
					SetFormMessage(error, true);
				}
				else
				{
					// Persist photo to application storage folder if selected
					if (!formPicturePath_.empty())
					{
						std::wstring appDataDir = store_.Path();
						size_t lastSlash = appDataDir.find_last_of(L"\\/");
						std::wstring photosDir = (lastSlash != std::wstring::npos) ? (appDataDir.substr(0, lastSlash) + L"\\photos") : L"";
						if (!photosDir.empty())
						{
							CreateDirectoryW(photosDir.c_str(), nullptr);
							std::wstring ext = L".jpg";
							size_t dot = formPicturePath_.find_last_of(L'.');
							if (dot != std::wstring::npos) ext = formPicturePath_.substr(dot);
							std::wstring destPath = photosDir + L"\\" + student.studentId + ext;

							if (_wcsicmp(formPicturePath_.c_str(), destPath.c_str()) != 0)
							{
								if (CopyFileW(formPicturePath_.c_str(), destPath.c_str(), FALSE))
								{
									student.profilePicturePath = destPath;
								}
								else
								{
									student.profilePicturePath = formPicturePath_;
								}
							}
							else
							{
								student.profilePicturePath = destPath;
							}
						}
					}

					StudentRecord previous{};
					bool hasPrevious = false;
					bool dbWritten = false;
					bool storeMutated = false;
					bool ok = false;
					if (formIsEdit_)
					{
						const StudentRecord* existing = store_.FindStudent(editingStudentId_);
						if (!existing) error = L"The student record could not be found.";
						else
						{
							previous = *existing; hasPrevious = true;
							ok = db_.UpdateRecord(editingStudentId_, student, error);
							dbWritten = ok;
							if (ok) { storeMutated = store_.UpdateStudent(editingStudentId_, student, error); ok = storeMutated && store_.Save(error); }
						}
					}
					else if (db_.FindById(student.studentId))
					{
						error = L"Student ID already exists in the database.";
					}
					else
					{
						ok = db_.InsertOrReplace(student, error);
						dbWritten = ok;
						if (ok) { storeMutated = store_.AddStudent(student, error); ok = storeMutated && store_.Save(error); }
					}

					if (!ok && dbWritten)
					{
						std::wstring rollbackError;
						if (storeMutated)
						{
							if (formIsEdit_) store_.UpdateStudent(student.studentId, previous, rollbackError);
							else store_.DeleteStudent(student.studentId, rollbackError);
							std::wstring saveRollbackError;
							if (!store_.Save(saveRollbackError) && rollbackError.empty()) rollbackError = saveRollbackError;
						}
						std::wstring dbRollbackError;
						if (formIsEdit_ && hasPrevious) db_.UpdateRecord(student.studentId, previous, dbRollbackError);
						else db_.DeleteRecord(student.studentId, dbRollbackError);
						if (!rollbackError.empty()) error += L"\nAccount-store restore also failed: " + rollbackError;
						if (!dbRollbackError.empty()) error += L"\nDatabase restore also failed: " + dbRollbackError;
					}

					if (!ok)
					{
						SetFormMessage(error, true);
					}
					else
					{
						RecordActivity(currentAccount_, formIsEdit_ ? L"Student record updated" : L"Student record added", L"Student Records",
							L"Student ID: " + student.studentId + L"; name: " + student.fullName);
						std::wstring msg = L"Student record for " + student.fullName + L" saved successfully.";
						MessageBoxW(window_, msg.c_str(), L"Success", MB_ICONINFORMATION);
						ShowStudentRecordsPage();
						UpdateDashboardStats();
					}
				}
			}
			break;
		case IDC_FORM_BACK:
		case IDC_FORM_CANCEL_BOTTOM:
			ShowStudentRecordsPage();
			break;
		case IDC_FORM_BROWSE:
			ChooseStudentPicture();
			break;
		case IDC_FORM_REMOVE:
			ClearStudentPicture();
			break;
		case IDC_FORM_GEN_ID:
			AutoGenerateStudentId();
			break;
		}
	}

	void Application::Logout()
	{
		if (hasCurrentAccount_) RecordActivity(currentAccount_, L"Logout", L"Account");
		hasCurrentAccount_ = false;
		currentAccount_ = {};
		ShowLoginPage();
	}

	bool Application::ChooseProfilePicture(HWND owner, HWND previewControl)
	{
		OPENFILENAMEW dialog{ sizeof(dialog) };
		wchar_t path[MAX_PATH]{};
		dialog.hwndOwner = owner;
		dialog.lpstrFilter = L"Image files (*.jpg;*.jpeg;*.png)\0*.jpg;*.jpeg;*.png\0All files\0*.*\0";
		dialog.lpstrFile = path;
		dialog.nMaxFile = MAX_PATH;
		dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
		if (!GetOpenFileNameW(&dialog))
		{
			DWORD dialogError = CommDlgExtendedError();
			if (dialogError) MessageBoxW(owner, L"The picture file dialog could not be opened. Please try again.", L"Profile Picture", MB_ICONERROR);
			return false;
		}
		selectedPicturePath_ = path;
		SetPreview(previewControl, selectedPicturePath_);
		if (selectedPicturePath_.empty() || !previewBitmap_)
		{
			MessageBoxW(owner, L"That image could not be loaded. Choose a valid JPG, JPEG, or PNG file.", L"Profile Picture", MB_ICONWARNING);
			return false;
		}
		return true;
	}

	void Application::RemoveProfilePicture(HWND previewControl)
	{
		selectedPicturePath_.clear();
		SetDefaultPreview(previewControl);
	}

	void Application::SetPreview(HWND previewControl, const std::wstring& path)
	{
		ClearPreview(previewControl);
		if (!previewControl || path.empty()) return;
		previewImage_ = Image::FromFile(path.c_str());
		if (!previewImage_ || previewImage_->GetLastStatus() != Ok)
		{
			delete previewImage_; previewImage_ = nullptr;
			selectedPicturePath_.clear();
			SetDefaultPreview(previewControl);
			return;
		}
		RECT box{}; GetClientRect(previewControl, &box);
		int width = static_cast<int>((std::max)(1L, box.right));
		int height = static_cast<int>((std::max)(1L, box.bottom));
		Bitmap scaled(width, height, PixelFormat32bppARGB);
		Graphics graphics(&scaled);
		graphics.Clear(Color(245, 247, 251)); // Match preview container background
		graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
		graphics.SetSmoothingMode(SmoothingModeAntiAlias);

		UINT imgW = previewImage_->GetWidth();
		UINT imgH = previewImage_->GetHeight();
		if (imgW > 0 && imgH > 0)
		{
			float scale = (std::min)(static_cast<float>(width) / imgW, static_cast<float>(height) / imgH);
			float destW = imgW * scale;
			float destH = imgH * scale;
			float destX = (width - destW) / 2.0f;
			float destY = (height - destH) / 2.0f;
			graphics.DrawImage(previewImage_, destX, destY, destW, destH);
		}

		if (scaled.GetHBITMAP(Color(245, 247, 251), &previewBitmap_) == Ok && previewBitmap_)
		{
			SetWindowTextW(previewControl, L"");
			SendMessageW(previewControl, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(previewBitmap_));
			InvalidateRect(previewControl, nullptr, TRUE); UpdateWindow(previewControl);
		}
	}

	void Application::SetDefaultPreview(HWND previewControl)
	{
		ClearPreview(previewControl);
		if (!previewControl) return;
		RECT box{}; GetClientRect(previewControl, &box);
		int width = static_cast<int>((std::max)(1L, box.right));
		int height = static_cast<int>((std::max)(1L, box.bottom));
		Bitmap placeholder(width, height, PixelFormat32bppARGB);
		Graphics graphics(&placeholder);
		graphics.SetSmoothingMode(SmoothingModeAntiAlias);
		graphics.Clear(Color(255, 241, 245, 249));
		SolidBrush silhouette(Color(255, 100, 116, 139));
		REAL scale = static_cast<REAL>((std::min)(width, height));
		graphics.FillEllipse(&silhouette, (width - scale * .28f) / 2, height * .16f, scale * .28f, scale * .28f);
		graphics.FillEllipse(&silhouette, (width - scale * .62f) / 2, height * .52f, scale * .62f, scale * .62f);
		if (placeholder.GetHBITMAP(Color(255, 255, 255), &previewBitmap_) == Ok && previewBitmap_)
		{
			SetWindowTextW(previewControl, L"");
			SendMessageW(previewControl, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(previewBitmap_));
			InvalidateRect(previewControl, nullptr, TRUE); UpdateWindow(previewControl);
		}
	}

	void Application::ClearPreview(HWND previewControl)
	{
		// This bitmap is shared by the registration and dashboard image controls.
		for (int id : { IDC_REG_PREVIEW, IDC_DASH_PROFILE_PREVIEW })
		{
			HWND control = GetDlgItem(window_, id);
			if (control) SendMessageW(control, STM_SETIMAGE, IMAGE_BITMAP, 0);
		}
		if (previewControl) SetWindowTextW(previewControl, L"");
		if (previewBitmap_) { DeleteObject(previewBitmap_); previewBitmap_ = nullptr; }
		delete previewImage_;
		previewImage_ = nullptr;
	}

	LRESULT CALLBACK Application::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
	{
		Application* application = reinterpret_cast<Application*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
		if (message == WM_NCCREATE)
		{
			application = reinterpret_cast<Application*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
			SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(application));
			application->window_ = hwnd;
		}
		return application ? application->HandleMessage(message, wParam, lParam) : DefWindowProcW(hwnd, message, wParam, lParam);
	}

	LRESULT Application::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam)
	{
		switch (message)
		{
		case WM_COMMAND:
		{
			int controlId = LOWORD(wParam);
			int notificationCode = HIWORD(wParam);
			if (activePage_ == pageLostFound_ && hasCurrentAccount_ &&
				((controlId == IDC_LF_SEARCH && notificationCode == EN_CHANGE) ||
				 ((controlId == IDC_LF_CATEGORY_FILTER || controlId == IDC_LF_TYPE_FILTER || controlId == IDC_LF_STATUS_FILTER) && notificationCode == CBN_SELCHANGE)))
			{
				RefreshLostFound();
				return 0;
			}
			if (activePage_ == pageDocumentRequests_ && hasCurrentAccount_ && (currentAccount_.role == Role::Admin || currentAccount_.role == Role::Registrar) &&
				controlId == IDC_DOCREQ_SEARCH && notificationCode == EN_CHANGE)
			{
				RefreshDocumentRequests();
				return 0;
			}
			if (activePage_ == pageDocumentRequests_ && hasCurrentAccount_ && (currentAccount_.role == Role::Admin || currentAccount_.role == Role::Registrar) &&
				(controlId == IDC_DOCREQ_FILTER_TYPE || controlId == IDC_DOCREQ_FILTER_STATUS) && notificationCode == CBN_SELCHANGE)
			{
				RefreshDocumentRequests();
				return 0;
			}
			if (controlId == IDC_PORTFOLIO_SEARCH && notificationCode == EN_CHANGE)
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) RefreshPortfolioStudentTable();
				return 0;
			}
			if (controlId == IDC_ID_SEARCH && notificationCode == EN_CHANGE)
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) RefreshDigitalIdTable();
				return 0;
			}
			if ((controlId == IDC_ID_COURSE_FILTER || controlId == IDC_ID_YEAR_FILTER || controlId == IDC_ID_SECTION_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) RefreshDigitalIdTable();
				return 0;
			}

			if (controlId == IDC_ATTEND_SEARCH && notificationCode == EN_CHANGE)
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) { RefreshAttendanceSummaryCards(); RefreshAttendanceTable(); }
				return 0;
			}
			if ((controlId == IDC_ATTEND_COURSE_FILTER || controlId == IDC_ATTEND_YEAR_FILTER || controlId == IDC_ATTEND_STATUS_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) { RefreshAttendanceSummaryCards(); RefreshAttendanceTable(); }
				return 0;
			}
			if (controlId == IDC_RECORDS_SEARCH && notificationCode == EN_CHANGE)
			{
				RefreshStudentTable();
				return 0;
			}
			if ((controlId == IDC_RECORDS_PROGRAM_FILTER || controlId == IDC_RECORDS_YEAR_FILTER || controlId == IDC_RECORDS_STATUS_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				RefreshStudentTable();
				return 0;
			}
			if ((controlId == IDC_GRADES_STUDENT_COMBO || controlId == IDC_GRADES_SEM_FILTER || controlId == IDC_GRADES_YEAR_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				RefreshAdminGradesTable();
				return 0;
			}
			if ((controlId == IDC_STUGRADES_SEM_FILTER || controlId == IDC_STUGRADES_YEAR_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				RefreshStudentGradesTable();
				return 0;
			}
			if ((controlId == IDC_ANALYTICS_YEAR_FILTER || controlId == IDC_ANALYTICS_SEM_FILTER ||
				 controlId == IDC_ANALYTICS_COURSE_FILTER || controlId == IDC_ANALYTICS_LEVEL_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				RefreshAnalyticsDashboard();
				return 0;
			}
			if ((controlId == IDC_RC_COURSE_FILTER || controlId == IDC_RC_YEAR_FILTER ||
				 controlId == IDC_RC_SEM_FILTER || controlId == IDC_RC_ACADYEAR_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
					RefreshAdminReportCardTable();
				return 0;
			}
			if ((controlId == IDC_SRC_SEM_FILTER || controlId == IDC_SRC_ACADYEAR_FILTER) && notificationCode == CBN_SELCHANGE)
			{
				if (hasCurrentAccount_)
					RefreshStudentReportCardTable();
				return 0;
			}

			HandleCommand(controlId, notificationCode, reinterpret_cast<HWND>(lParam));
			return 0;
		}
		case WM_NOTIFY:
		{
			LPNMHDR nmhdr = reinterpret_cast<LPNMHDR>(lParam);
			if (nmhdr && nmhdr->idFrom == IDC_DASH_ADMIN_TASKS && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (nmhdr->code != LVN_ITEMCHANGED || (reinterpret_cast<LPNMLISTVIEW>(lParam)->uNewState & LVIS_SELECTED)) OpenSelectedAdminTask();
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_DASH_ADMIN_ACTIVITY && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (nmhdr->code != LVN_ITEMCHANGED || (reinterpret_cast<LPNMLISTVIEW>(lParam)->uNewState & LVIS_SELECTED)) OpenSelectedDashboardActivity();
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_LF_TABLE && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (nmhdr->code != LVN_ITEMCHANGED || (reinterpret_cast<LPNMLISTVIEW>(lParam)->uNewState & LVIS_SELECTED)) LoadSelectedLostFound();
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_LF_CLAIMS && nmhdr->code == LVN_ITEMCHANGED)
			{
				auto* change = reinterpret_cast<LPNMLISTVIEW>(lParam);
				if (change && (change->uNewState & LVIS_SELECTED))
				{
					int row = ListView_GetNextItem(lostFoundClaimsTable_, -1, LVNI_SELECTED);
					if (row >= 0)
					{
						LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = row;
						if (ListView_GetItem(lostFoundClaimsTable_, &item) && static_cast<size_t>(item.lParam) < lostFoundClaimRows_.size())
						{
							const auto& selectedClaim = lostFoundClaimRows_[item.lParam];
							SetWindowTextW(lostFoundClaimRemarks_, selectedClaim.verificationRemarks.c_str());
							SetWindowTextW(lostFoundClaimDescription_, selectedClaim.claimDescription.c_str());
						}
					}
				}
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_DOCREQ_TABLE && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (nmhdr->code == LVN_ITEMCHANGED)
				{
					auto* change = reinterpret_cast<LPNMLISTVIEW>(lParam);
					if (!change || !(change->uNewState & LVIS_SELECTED)) return 0;
				}
				if (hasCurrentAccount_ && (currentAccount_.role == Role::Admin || currentAccount_.role == Role::Registrar || currentAccount_.role == Role::Student)) LoadSelectedDocumentRequestForReview();
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_ACTIVITY_TABLE && nmhdr->code == LVN_ITEMCHANGED)
			{
				auto* change = reinterpret_cast<LPNMLISTVIEW>(lParam);
				if ((change->uNewState & LVIS_SELECTED) && hasCurrentAccount_ && currentAccount_.role == Role::Admin) ShowSelectedActivityLog();
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_RECORDS_TABLE && (nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
				{
					int row = ListView_GetNextItem(recordsTable_, -1, LVNI_SELECTED);
					if (row >= 0)
					{
						wchar_t id[128]{};
						ListView_GetItemText(recordsTable_, row, 0, id, 128);
						const StudentRecord* student = db_.FindById(id);
						if (!student) student = store_.FindStudent(id);
						if (student) ShowStudentForm(student);
					}
				}
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_GRADES_TABLE && (nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
				{
					int row = ListView_GetNextItem(gradesTable_, -1, LVNI_SELECTED);
					if (row >= 0)
					{
						LVITEMW item{};
						item.mask = LVIF_PARAM;
						item.iItem = row;
						if (ListView_GetItem(gradesTable_, &item))
						{
							const GradeRecord* gr = db_.FindGradeById(static_cast<int64_t>(item.lParam));
							if (gr) ShowGradeForm(gr);
						}
					}
				}
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_ID_TABLE && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
				{
					if (nmhdr->code == LVN_ITEMCHANGED)
					{
						auto* change = reinterpret_cast<LPNMLISTVIEW>(lParam);
						if (!change || !(change->uNewState & LVIS_SELECTED)) return 0;
					}
					int row = ListView_GetNextItem(digitalIdTable_, -1, LVNI_SELECTED);
					if (row >= 0) { wchar_t id[256]{}; ListView_GetItemText(digitalIdTable_, row, 0, id, 256); digitalIdSelectedStudentId_ = id; PreviewSelectedDigitalId(); }
				}
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_PORTFOLIO_STUDENTS && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (hasCurrentAccount_ && currentAccount_.role == Role::Admin) RefreshSelectedAdminPortfolio();
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_TEACHER_ASSIGN_TABLE && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				if (activePage_ == pageTeacherDashboard_)
				{
					int row = ListView_GetNextItem(teacherAssignTable_, -1, LVNI_SELECTED);
					if (row >= 0)
					{
						LVITEMW item{};
						item.mask = LVIF_PARAM;
						item.iItem = row;
						int assignIdx = ListView_GetItem(teacherAssignTable_, &item) ? static_cast<int>(item.lParam) : row;
						if (assignIdx >= 0 && assignIdx < static_cast<int>(teacherCurrentAssignments_.size()))
						{
							if (nmhdr->code == LVN_ITEMCHANGED)
							{
								UpdateTeacherDetailPanel(assignIdx);
							}
							else
							{
								ShowTeacherStudentsPage(teacherCurrentAssignments_[assignIdx]);
							}
						}
					}
				}
				else if (activePage_ == pageTeacherForm_ && nmhdr->code == LVN_ITEMCHANGED && teacherFormAssignTable_)
				{
					int row = ListView_GetNextItem(teacherFormAssignTable_, -1, LVNI_SELECTED);
					if (row >= 0)
					{
						wchar_t subj[64]{}, sec[64]{}, ay[64]{}, sem[64]{};
						ListView_GetItemText(teacherFormAssignTable_, row, 1, subj, 64);
						ListView_GetItemText(teacherFormAssignTable_, row, 2, sec, 64);
						ListView_GetItemText(teacherFormAssignTable_, row, 3, ay, 64);
						ListView_GetItemText(teacherFormAssignTable_, row, 4, sem, 64);
						SetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SUBJ, subj);
						SetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_SEC, sec);
						SetDlgItemTextW(window_, IDC_TEACHER_ASSIGN_ADD_AY, ay);
						HWND semCombo = GetDlgItem(window_, IDC_TEACHER_ASSIGN_ADD_SEM);
						if (semCombo)
						{
							int idx = static_cast<int>(SendMessageW(semCombo, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(sem)));
							if (idx >= 0) SendMessageW(semCombo, CB_SETCURSEL, idx, 0);
						}
					}
				}
				return 0;
			}
			if (nmhdr && nmhdr->idFrom == IDC_TEACHER_STUDENTS_TABLE && (nmhdr->code == LVN_ITEMCHANGED || nmhdr->code == NM_DBLCLK || nmhdr->code == NM_RETURN))
			{
				int row = ListView_GetNextItem(teacherStudentsTable_, -1, LVNI_SELECTED);
				if (row >= 0)
				{
					wchar_t sId[64]{};
					wchar_t sName[128]{};
					wchar_t sGrade[64]{};
					ListView_GetItemText(teacherStudentsTable_, row, 0, sId, 64);
					ListView_GetItemText(teacherStudentsTable_, row, 1, sName, 128);
					ListView_GetItemText(teacherStudentsTable_, row, 4, sGrade, 64);
					teacherSelectedStudentId_ = sId;
					if (teacherGradeTargetStudent_)
					{
						std::wstring disp = std::wstring(sName) + L" (" + sId + L")";
						SetWindowTextW(teacherGradeTargetStudent_, disp.c_str());
					}
					if (teacherGradeCurrentVal_)
					{
						SetWindowTextW(teacherGradeCurrentVal_, sGrade);
					}
					if (teacherGradeProposedEdit_)
					{
						SetWindowTextW(teacherGradeProposedEdit_, (std::wstring(sGrade) == L"No Grade") ? L"" : sGrade);
						SetFocus(teacherGradeProposedEdit_);
					}
				}
				return 0;
			}
			break;
		}
		case WM_CTLCOLORSTATIC:
		{
			HDC dc = reinterpret_cast<HDC>(wParam);
			HWND control = reinterpret_cast<HWND>(lParam);
			RECT rect{};
			GetWindowRect(control, &rect);
			POINT point{ rect.left, rect.top };
			ScreenToClient(window_, &point);
			int ctrlId = GetDlgCtrlID(control);
			if (activePage_ == pageLogin_ && point.x < 440)
			{
				SetBkMode(dc, TRANSPARENT);
				SetTextColor(dc, RGB(255, 255, 255));
				return reinterpret_cast<LRESULT>(GetStockObject(HOLLOW_BRUSH));
			}

			if (activePage_ == pageTeacherDashboard_ || activePage_ == pageTeacherStudents_ || activePage_ == pageTeacherChangePass_ || activePage_ == pageTeacherProfile_ || activePage_ == pageTeacherRequests_ || activePage_ == pageTeacherHistory_)
			{
				SetBkMode(dc, TRANSPARENT);
				if (point.x < 230 || point.y < 85)
				{
					SetBkColor(dc, RGB(10, 18, 35));
					SetTextColor(dc, (ctrlId == 9292 || ctrlId == 9202 || ctrlId == 9602 || ctrlId == 9702 || ctrlId == 9721 || ctrlId == 9751 || ctrlId == 9771 || ctrlId == 1411) ? RGB(148, 163, 184) : RGB(255, 255, 255));
					return reinterpret_cast<LRESULT>(teacherDarkNavyBrush_);
				}

				// Summary Card values (large numbers / accent text)
				if (ctrlId == 9204) { SetBkColor(dc, RGB(13, 25, 48)); SetTextColor(dc, RGB(56, 189, 248)); return reinterpret_cast<LRESULT>(teacherCardBrush_); }
				if (ctrlId == 9206) { SetBkColor(dc, RGB(13, 25, 48)); SetTextColor(dc, RGB(74, 222, 128)); return reinterpret_cast<LRESULT>(teacherCardBrush_); }
				if (ctrlId == 9207) { SetBkColor(dc, RGB(13, 25, 48)); SetTextColor(dc, RGB(192, 132, 252)); return reinterpret_cast<LRESULT>(teacherCardBrush_); }
				if (ctrlId == 9208) { SetBkColor(dc, RGB(13, 25, 48)); SetTextColor(dc, RGB(251, 191, 36)); return reinterpret_cast<LRESULT>(teacherCardBrush_); }

				// Summary Card muted labels
				if (ctrlId == 9203 || ctrlId == 9205 || ctrlId == 9215 || ctrlId == 9216)
				{
					SetBkColor(dc, RGB(13, 25, 48));
					SetTextColor(dc, RGB(148, 163, 184));
					return reinterpret_cast<LRESULT>(teacherCardBrush_);
				}

				// Hero Banner in details panel
				if (ctrlId == 9261) { SetBkColor(dc, RGB(20, 38, 72)); SetTextColor(dc, RGB(255, 255, 255)); return reinterpret_cast<LRESULT>(teacherCardBrush_); }
				if (ctrlId == 9262) { SetBkColor(dc, RGB(20, 38, 72)); SetTextColor(dc, RGB(56, 189, 248)); return reinterpret_cast<LRESULT>(teacherCardBrush_); }

				// Bottom Note Banner
				if (ctrlId == 9295) { SetBkColor(dc, RGB(13, 25, 48)); SetTextColor(dc, RGB(147, 197, 253)); return reinterpret_cast<LRESULT>(teacherCardBrush_); }

				// Default card labels
				SetBkColor(dc, RGB(13, 25, 48));
				SetTextColor(dc, RGB(226, 232, 240));
				return reinterpret_cast<LRESULT>(teacherCardBrush_);
			}

			bool inSidebar = false;
			if (activePage_ == pageLogin_ && point.x < 440) inSidebar = true;
			else if ((activePage_ == pageDashboard_ || activePage_ == pageRecords_ || activePage_ == pageStudentForm_ ||
					  activePage_ == pageGrades_ || activePage_ == pageGradeForm_ || activePage_ == pageStudentGrades_ ||
					  activePage_ == pageAnalytics_ || activePage_ == pageAttendance_ || activePage_ == pageAttendForm_ || activePage_ == pageStudentAttend_ || activePage_ == pageRanking_ || activePage_ == pageStudentRanking_ || activePage_ == pageReportCard_ || activePage_ == pageStudentReportCard_ || activePage_ == pageDigitalId_ || activePage_ == pageMyDigitalId_ ||
					  activePage_ == pageAdminPortfolio_ || activePage_ == pageStudentPortfolio_ || activePage_ == pageAchievementForm_ || activePage_ == pageActivityLogs_ || activePage_ == pageDocumentRequests_ || activePage_ == pageLostFound_) && point.x < 230) inSidebar = true;

			SetBkMode(dc, TRANSPARENT);
			if (inSidebar)
			{
				SetBkColor(dc, Navy);
				SetTextColor(dc, RGB(255, 255, 255));
				return reinterpret_cast<LRESULT>(navyBrush_);
			}

			if (ctrlId == IDC_FORM_MESSAGE || ctrlId == IDC_GRADEFORM_MESSAGE)
			{
				bool isError = GetPropW(control, L"DFCAMCLP_IS_ERROR") != nullptr && reinterpret_cast<INT_PTR>(GetPropW(control, L"DFCAMCLP_IS_ERROR")) == 1;
				SetBkColor(dc, RGB(255, 255, 255));
				SetTextColor(dc, isError ? RGB(220, 38, 38) : RGB(22, 163, 74));
				return reinterpret_cast<LRESULT>(cardBrush_);
			}

			if ((activePage_ == pageStudentForm_ || activePage_ == pageGradeForm_) && point.x >= 255)
			{
				SetBkColor(dc, RGB(255, 255, 255));
				SetTextColor(dc, Text);
				return reinterpret_cast<LRESULT>(cardBrush_);
			}

			if ((activePage_ == pageAdminPortfolio_ && point.x >= 255 && point.y >= 60) ||
				(activePage_ == pageStudentPortfolio_ && point.x >= 255 && point.y >= 85) ||
				(activePage_ == pageAchievementForm_ && point.x >= 255 && point.y >= 75))
			{
				SetBkColor(dc, RGB(255, 255, 255)); SetTextColor(dc, Text);
				return reinterpret_cast<LRESULT>(cardBrush_);
			}

			if ((activePage_ == pageGrades_ || activePage_ == pageStudentGrades_) && point.y >= 150 && point.y <= 225)
			{
				SetBkColor(dc, RGB(255, 255, 255));
				SetTextColor(dc, Text);
				return reinterpret_cast<LRESULT>(cardBrush_);
			}

			if (activePage_ == pageAnalytics_)
			{
				if ((point.y >= 148 && point.y <= 222) || (point.y >= 470 && point.y <= 508 && point.x >= 730))
				{
					SetBkColor(dc, RGB(255, 255, 255));
					if (ctrlId == IDC_ANALYTICS_STAT_AVG_GWA || ctrlId == IDC_ANALYTICS_STAT_GRADED_COUNT)
						SetTextColor(dc, RGB(37, 99, 235));
					else if (ctrlId == IDC_ANALYTICS_STAT_COMPLETE_COUNT)
						SetTextColor(dc, RGB(22, 163, 74));
					else if (ctrlId == IDC_ANALYTICS_STAT_INCOMPLETE_COUNT)
						SetTextColor(dc, RGB(234, 179, 8));
					else
						SetTextColor(dc, Text);
					return reinterpret_cast<LRESULT>(cardBrush_);
				}
			}

			SetBkColor(dc, Background);
			SetTextColor(dc, Text);
			return reinterpret_cast<LRESULT>(backgroundBrush_);
		}
		case WM_CTLCOLOREDIT:
		{
			HDC dc = reinterpret_cast<HDC>(wParam);
			if (activePage_ == pageTeacherDashboard_ || activePage_ == pageTeacherStudents_ || activePage_ == pageTeacherChangePass_ || activePage_ == pageTeacherProfile_ || activePage_ == pageTeacherRequests_ || activePage_ == pageTeacherHistory_)
			{
				SetBkColor(dc, RGB(20, 35, 65));
				SetTextColor(dc, RGB(255, 255, 255));
				return reinterpret_cast<LRESULT>(teacherCardBrush_);
			}
			SetBkColor(dc, RGB(255, 255, 255));
			SetTextColor(dc, Text);
			return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
		}
		case WM_CTLCOLORLISTBOX:
		{
			HDC dc = reinterpret_cast<HDC>(wParam);
			if (activePage_ == pageTeacherDashboard_ || activePage_ == pageTeacherStudents_ || activePage_ == pageTeacherChangePass_ || activePage_ == pageTeacherProfile_ || activePage_ == pageTeacherRequests_ || activePage_ == pageTeacherHistory_)
			{
				SetBkColor(dc, RGB(20, 35, 65));
				SetTextColor(dc, RGB(255, 255, 255));
				return reinterpret_cast<LRESULT>(teacherCardBrush_);
			}
			SetBkColor(dc, RGB(255, 255, 255));
			SetTextColor(dc, Text);
			return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
		}
		case WM_PAINT:
		{
			PAINTSTRUCT paint{};
			HDC dc = BeginPaint(window_, &paint);
			if (activePage_ == pageTeacherDashboard_ || activePage_ == pageTeacherStudents_ || activePage_ == pageTeacherChangePass_ || activePage_ == pageTeacherProfile_ || activePage_ == pageTeacherRequests_ || activePage_ == pageTeacherHistory_)
			{
				FillRect(dc, &paint.rcPaint, teacherDarkNavyBrush_);
			}
			else
			{
				FillRect(dc, &paint.rcPaint, backgroundBrush_);
			}

			// Apply responsive scale transform for all card and UI drawing
			XFORM xform{};
			bool dashboardLayout = activePage_ == pageDashboard_ || activePage_ == pageRecords_ || activePage_ == pageStudentForm_ ||
				activePage_ == pageGrades_ || activePage_ == pageGradeForm_ || activePage_ == pageStudentGrades_ || activePage_ == pageAnalytics_ ||
				activePage_ == pageAttendance_ || activePage_ == pageAttendForm_ || activePage_ == pageStudentAttend_ || activePage_ == pageRanking_ ||
				activePage_ == pageStudentRanking_ || activePage_ == pageReportCard_ || activePage_ == pageStudentReportCard_ || activePage_ == pageDigitalId_ ||
				activePage_ == pageMyDigitalId_ || activePage_ == pageAdminPortfolio_ || activePage_ == pageStudentPortfolio_ ||
				activePage_ == pageAchievementForm_ || activePage_ == pageActivityLogs_ || activePage_ == pageDocumentRequests_ || activePage_ == pageLostFound_ ||
				activePage_ == pageTeacherDashboard_ || activePage_ == pageTeacherStudents_ || activePage_ == pageTeacherChangePass_ || activePage_ == pageTeacherProfile_ || activePage_ == pageTeacherRequests_ || activePage_ == pageTeacherHistory_ || activePage_ == pageTeacherManagement_ || activePage_ == pageTeacherForm_ || activePage_ == pageAdminApproval_;
		xform.eM11 = static_cast<FLOAT>(dashboardLayout ? contentScaleX_ : scaleX_);
			xform.eM12 = 0;
			xform.eM21 = 0;
			xform.eM22 = (FLOAT)scaleY_;
			xform.eDx = static_cast<FLOAT>(dashboardLayout ? 230.0 * (1.0 - contentScaleX_) : 0.0);
			xform.eDy = 0;
			SetGraphicsMode(dc, GM_ADVANCED);
			SetWorldTransform(dc, &xform);

			if (activePage_ == pageLogin_)
			{
				const int panelHeight = designHeight_;
				if (loginSchoolPhoto_ && loginSchoolPhoto_->GetWidth() && loginSchoolPhoto_->GetHeight())
				{
					Graphics graphics(dc);
					graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
					graphics.SetPixelOffsetMode(PixelOffsetModeHighQuality);
					const double sourceAspect = static_cast<double>(loginSchoolPhoto_->GetWidth()) / loginSchoolPhoto_->GetHeight();
					const double panelAspect = 440.0 / panelHeight;
					REAL sx = 0, sy = 0, sw = static_cast<REAL>(loginSchoolPhoto_->GetWidth()), sh = static_cast<REAL>(loginSchoolPhoto_->GetHeight());
					if (sourceAspect > panelAspect)
					{
						sw = static_cast<REAL>(loginSchoolPhoto_->GetHeight() * panelAspect);
						sx = (static_cast<REAL>(loginSchoolPhoto_->GetWidth()) - sw) * 0.5f;
					}
					else
					{
						sh = static_cast<REAL>(loginSchoolPhoto_->GetWidth() / panelAspect);
						sy = (static_cast<REAL>(loginSchoolPhoto_->GetHeight()) - sh) * 0.5f;
					}
					const RectF destination(0.0f, 0.0f, 440.0f, static_cast<REAL>(panelHeight));
					graphics.DrawImage(loginSchoolPhoto_, destination, sx, sy, sw, sh, UnitPixel);
					SolidBrush tint(Color(112, 8, 23, 48));
					graphics.FillRectangle(&tint, 0, 0, 440, panelHeight);
					if (loginSchoolLogo_ && loginSchoolLogo_->GetLastStatus() == Ok)
					{
						GraphicsPath circle;
						circle.AddEllipse(157, 116, 126, 126);
						graphics.SetClip(&circle);
						graphics.DrawImage(loginSchoolLogo_, Rect(157, 116, 126, 126));
						graphics.ResetClip();
					}
				}
				else
				{
					RECT left{ 0, 0, 440, panelHeight };
					FillRect(dc, &left, navyBrush_);
				}
			}
			else if (activePage_ == pageDashboard_ || activePage_ == pageRecords_ || activePage_ == pageStudentForm_ ||
					 activePage_ == pageGrades_ || activePage_ == pageGradeForm_ || activePage_ == pageStudentGrades_ ||
					 activePage_ == pageAnalytics_ || activePage_ == pageDigitalId_ || activePage_ == pageMyDigitalId_ ||
					 activePage_ == pageAdminPortfolio_ || activePage_ == pageStudentPortfolio_ || activePage_ == pageAchievementForm_ || activePage_ == pageActivityLogs_ || activePage_ == pageDocumentRequests_ || activePage_ == pageLostFound_ ||
					 activePage_ == pageTeacherDashboard_ || activePage_ == pageTeacherStudents_ || activePage_ == pageTeacherChangePass_ || activePage_ == pageTeacherProfile_ || activePage_ == pageTeacherRequests_ || activePage_ == pageTeacherHistory_ || activePage_ == pageTeacherManagement_ || activePage_ == pageTeacherForm_ || activePage_ == pageAdminApproval_)
			{
				// Navy Sidebar
				RECT sidebar{ 0, 0, 230, paint.rcPaint.bottom };
				FillRect(dc, &sidebar, navyBrush_);

				HPEN sepPen = CreatePen(PS_SOLID, 1, RGB(35, 50, 85));
				HGDIOBJ oldPen = SelectObject(dc, sepPen);

				// Header separator
				MoveToEx(dc, 20, 82, nullptr);
				LineTo(dc, 210, 82);

				// Sidebar right border
				MoveToEx(dc, 230, 0, nullptr);
				LineTo(dc, 230, paint.rcPaint.bottom);

				// Sidebar user separator
				MoveToEx(dc, 20, 582, nullptr);
				LineTo(dc, 210, 582);

				SelectObject(dc, oldPen);
				DeleteObject(sepPen);

				// Draw content cards
				if (activePage_ == pageActivityLogs_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen); HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);
					RoundRect(dc, 255, 62, 1180, 183, 10, 10);
					RoundRect(dc, 255, 187, 1180, 517, 10, 10);
					RoundRect(dc, 255, 520, 1180, 675, 10, 10);
					SelectObject(dc, prevBrush); SelectObject(dc, prevPen); DeleteObject(borderPen);
				}
				else if (activePage_ == pageRecords_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Filter card
					RoundRect(dc, 255, 105, 1180, 150, 10, 10);

					// Table card
					RoundRect(dc, 255, 155, 1180, 608, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageStudentForm_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Left Card (Personal Info)
					RoundRect(dc, 260, 105, 700, 620, 12, 12);

					// Right Card (Academic Info)
					RoundRect(dc, 715, 105, 1180, 620, 12, 12);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageGrades_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Filter card
					RoundRect(dc, 255, 105, 1180, 148, 10, 10);
					// GWA summary card
					RoundRect(dc, 255, 152, 1180, 222, 10, 10);
					// Table card
					RoundRect(dc, 255, 226, 1180, 600, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageGradeForm_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Left Card (Student & Subject Info)
					RoundRect(dc, 260, 105, 715, 530, 12, 12);
					// Right Card (Academic & Grade Info)
					RoundRect(dc, 725, 105, 1180, 530, 12, 12);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageStudentGrades_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Filter card
					RoundRect(dc, 255, 105, 1180, 148, 10, 10);
					// GWA summary card
					RoundRect(dc, 255, 152, 1180, 222, 10, 10);
					// Table card
					RoundRect(dc, 255, 226, 1180, 655, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageAnalytics_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Toolbar Card
					RoundRect(dc, 255, 100, 1180, 144, 8, 8);

					// 4 Metric Cards
					RoundRect(dc, 260, 148, 485, 222, 10, 10);
					RoundRect(dc, 495, 148, 715, 222, 10, 10);
					RoundRect(dc, 725, 148, 945, 222, 10, 10);
					RoundRect(dc, 955, 148, 1180, 222, 10, 10);

					// Chart 1: GWA Distribution Card
					RoundRect(dc, 260, 228, 715, 464, 10, 10);

					// Chart 2: Course Performance Card
					RoundRect(dc, 725, 228, 1180, 464, 10, 10);

					// Chart 3: Semester & Year Comparison Card
					RoundRect(dc, 260, 470, 715, 690, 10, 10);

					// Card 4: Subject Performance Table Card
					RoundRect(dc, 725, 470, 1180, 690, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);

					DrawAnalyticsCharts(dc);
				}
				else if (activePage_ == pageAdminPortfolio_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen); HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);
					RoundRect(dc, 255, 65, 540, 665, 10, 10);
					RoundRect(dc, 545, 65, 1180, 192, 10, 10);
					RoundRect(dc, 545, 197, 1180, 359, 10, 10);
					RoundRect(dc, 545, 364, 1180, 510, 10, 10);
					RoundRect(dc, 545, 514, 1180, 675, 10, 10);
					SelectObject(dc, prevBrush); SelectObject(dc, prevPen); DeleteObject(borderPen);
				}
				else if (activePage_ == pageStudentPortfolio_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen); HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);
					RoundRect(dc, 255, 90, 1180, 234, 10, 10);
					RoundRect(dc, 255, 240, 1180, 423, 10, 10);
					RoundRect(dc, 255, 426, 1180, 560, 10, 10);
					RoundRect(dc, 255, 565, 1180, 692, 10, 10);
					SelectObject(dc, prevBrush); SelectObject(dc, prevPen); DeleteObject(borderPen);
				}
				else if (activePage_ == pageAchievementForm_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen); HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);
					RoundRect(dc, 255, 80, 1180, 625, 12, 12);
					SelectObject(dc, prevBrush); SelectObject(dc, prevPen); DeleteObject(borderPen);
				}
				else if (activePage_ == pageRanking_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Toolbar card
					RoundRect(dc, 255, 100, 1180, 150, 8, 8);

					// Summary cards
					RoundRect(dc, 260, 195, 395, 260, 10, 10);
					RoundRect(dc, 405, 195, 515, 260, 10, 10);
					RoundRect(dc, 525, 195, 635, 260, 10, 10);

					// Table card
					RoundRect(dc, 255, 255, 1020, 665, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageStudentRanking_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Filter card
					RoundRect(dc, 255, 100, 1180, 150, 8, 8);

					// Summary cards
					RoundRect(dc, 260, 155, 415, 225, 10, 10);
					RoundRect(dc, 425, 155, 575, 225, 10, 10);
					RoundRect(dc, 585, 155, 735, 225, 10, 10);

					// Table card
					RoundRect(dc, 255, 225, 1180, 645, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageReportCard_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Toolbar card
					RoundRect(dc, 255, 100, 1180, 150, 8, 8);

					// Summary cards
					RoundRect(dc, 260, 195, 395, 260, 10, 10);
					RoundRect(dc, 405, 195, 565, 260, 10, 10);

					// Table card
					RoundRect(dc, 255, 255, 1020, 605, 10, 10);

					// Preview card
					RoundRect(dc, 255, 610, 1180, 700, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageStudentReportCard_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);

					// Filter card
					RoundRect(dc, 255, 100, 1180, 150, 8, 8);

					// Summary cards
					RoundRect(dc, 260, 155, 415, 225, 10, 10);
					RoundRect(dc, 425, 155, 575, 225, 10, 10);
					RoundRect(dc, 585, 155, 735, 225, 10, 10);

					// Table card
					RoundRect(dc, 255, 225, 1180, 645, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageDashboard_)
				{
					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, cardBrush_);
					if (hasCurrentAccount_ && currentAccount_.role == Role::Admin)
					{
						for (int x : {255, 485, 715, 945}) RoundRect(dc, x, 100, x + 220, 160, 10, 10);
						for (int i = 0; i < 6; ++i) { int x = 255 + i * 153; RoundRect(dc, x, 187, x + 145, 246, 9, 9); }
						for (int x : {255, 475, 695}) RoundRect(dc, x, 270, x + 205, 330, 9, 9);
						RoundRect(dc, 250, 354, 755, 686, 10, 10);
						RoundRect(dc, 768, 354, 1180, 686, 10, 10);
					}
					else
					{
						// Preserve the existing student dashboard cards and layout.
						RoundRect(dc, 260, 115, 515, 235, 12, 12);
						RoundRect(dc, 525, 115, 770, 235, 12, 12);
						RoundRect(dc, 780, 115, 1160, 245, 12, 12);
						RoundRect(dc, 260, 260, 1160, 680, 12, 12);
					}

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageTeacherDashboard_)
				{
					// Dark navy sidebar
					RECT sidebar{ 0, 0, 230, paint.rcPaint.bottom };
					FillRect(dc, &sidebar, teacherDarkNavyBrush_);

					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(30, 58, 102));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, teacherCardBrush_);

					// Top bar subtle separator
					MoveToEx(dc, 250, 92, nullptr);
					LineTo(dc, 1180, 92);

					// 4 Summary Cards (evenly spaced 255..475, 490..710, 725..945, 960..1180)
					RoundRect(dc, 255, 102, 475, 180, 12, 12);   // Assigned Subjects
					RoundRect(dc, 490, 102, 710, 180, 12, 12);   // Total Students
					RoundRect(dc, 725, 102, 945, 180, 12, 12);   // Current Semester
					RoundRect(dc, 960, 102, 1180, 180, 12, 12);  // Academic Year

					// Colored accent icon badges on the left of each summary card (no overlap with text)
					auto drawAccentBadge = [&](int x, int y, COLORREF color) {
						HBRUSH b = CreateSolidBrush(color);
						HPEN p = CreatePen(PS_SOLID, 1, color);
						HGDIOBJ ob = SelectObject(dc, b);
						HGDIOBJ op = SelectObject(dc, p);
						RoundRect(dc, x, y, x + 32, y + 48, 8, 8);
						SelectObject(dc, ob);
						SelectObject(dc, op);
						DeleteObject(b);
						DeleteObject(p);
					};
					drawAccentBadge(267, 117, RGB(0, 140, 255));   // Neon Blue
					drawAccentBadge(502, 117, RGB(16, 185, 129));  // Emerald Green
					drawAccentBadge(737, 117, RGB(147, 51, 234));  // Purple
					drawAccentBadge(972, 117, RGB(245, 158, 11));  // Amber

					SelectObject(dc, teacherCardBrush_);
					SelectObject(dc, borderPen);

					// Left Panel: Assigned Subjects Table Card
					RoundRect(dc, 255, 195, 855, 650, 12, 12);

					// Right Panel: Subject Details Card
					RoundRect(dc, 870, 195, 1180, 650, 12, 12);

					// Inner Hero Banner inside Subject Details Card
					HBRUSH heroBrush = CreateSolidBrush(RGB(20, 38, 72));
					HPEN heroPen = CreatePen(PS_SOLID, 1, RGB(37, 99, 235));
					SelectObject(dc, heroBrush);
					SelectObject(dc, heroPen);
					RoundRect(dc, 880, 240, 1170, 318, 10, 10);
					SelectObject(dc, teacherCardBrush_);
					SelectObject(dc, borderPen);
					DeleteObject(heroBrush);
					DeleteObject(heroPen);

					// Bottom Info Notice Banner
					RoundRect(dc, 255, 660, 1180, 700, 10, 10);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageTeacherStudents_)
				{
					// Dark navy sidebar
					RECT sidebar{ 0, 0, 230, paint.rcPaint.bottom };
					FillRect(dc, &sidebar, teacherDarkNavyBrush_);

					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(30, 58, 102));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, teacherCardBrush_);

					// Left Panel: Enrolled Students Table Card
					RoundRect(dc, 255, 95, 855, 695, 12, 12);

					// Right Panel: Submit Grade Request Card
					RoundRect(dc, 870, 95, 1180, 695, 12, 12);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageTeacherChangePass_)
				{
					RECT sidebar{ 0, 0, 230, paint.rcPaint.bottom };
					FillRect(dc, &sidebar, teacherDarkNavyBrush_);

					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(30, 58, 102));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, teacherCardBrush_);

					// Change Password Card
					RoundRect(dc, 255, 105, 715, 445, 12, 12);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageTeacherProfile_)
				{
					RECT sidebar{ 0, 0, 230, paint.rcPaint.bottom };
					FillRect(dc, &sidebar, teacherDarkNavyBrush_);

					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(30, 58, 102));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, teacherCardBrush_);

					RoundRect(dc, 255, 98, 785, 536, 12, 12);
					RoundRect(dc, 800, 98, 1180, 536, 12, 12);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageTeacherRequests_)
				{
					RECT sidebar{ 0, 0, 230, paint.rcPaint.bottom };
					FillRect(dc, &sidebar, teacherDarkNavyBrush_);

					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(30, 58, 102));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, teacherCardBrush_);

					RoundRect(dc, 255, 98, 635, 680, 12, 12);
					RoundRect(dc, 645, 98, 1180, 680, 12, 12);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
				else if (activePage_ == pageTeacherHistory_)
				{
					RECT sidebar{ 0, 0, 230, paint.rcPaint.bottom };
					FillRect(dc, &sidebar, teacherDarkNavyBrush_);

					HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(30, 58, 102));
					HGDIOBJ prevPen = SelectObject(dc, borderPen);
					HGDIOBJ prevBrush = SelectObject(dc, teacherCardBrush_);

					RoundRect(dc, 255, 98, 1180, 685, 12, 12);

					SelectObject(dc, prevBrush);
					SelectObject(dc, prevPen);
					DeleteObject(borderPen);
				}
			}

			// Restore default transform
			XFORM identity{};
			identity.eM11 = 1; identity.eM22 = 1;
			identity.eM12 = 0; identity.eM21 = 0;
			identity.eDx = 0; identity.eDy = 0;
			SetWorldTransform(dc, &identity);
			SetGraphicsMode(dc, GM_COMPATIBLE);

			EndPaint(window_, &paint);
			return 0;
		}
		case WM_GETMINMAXINFO:
		{
			MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
			mmi->ptMinTrackSize.x = 900;
			mmi->ptMinTrackSize.y = 600;
			return 0;
		}
		case WM_SIZE:
		{
			RECT client{};
			GetClientRect(window_, &client);
			int newWidth = client.right;
			int newHeight = client.bottom;

			// Enforce minimum window size
			if (newWidth < 900) newWidth = 900;
			if (newHeight < 600) newHeight = 600;

			ApplyResponsiveLayout(newWidth, newHeight);
			if (rcPreviewPanel_)
			{
				RECT preview{}; GetClientRect(rcPreviewPanel_, &preview);
				SCROLLINFO scroll{}; scroll.cbSize = sizeof(scroll); scroll.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
				scroll.nMin = 0; scroll.nMax = (std::max)(0, rcPreviewContentHeight_ - 1);
				scroll.nPage = static_cast<UINT>((std::max)(0L, preview.bottom)); scroll.nPos = rcPreviewScrollPos_;
				SetScrollInfo(rcPreviewPanel_, SB_VERT, &scroll, TRUE);
			}
			return 0;
		}
		case WM_VSCROLL:
		{
			if (reinterpret_cast<HWND>(lParam) == rcPreviewPanel_)
			{
				SCROLLINFO si{}; si.cbSize = sizeof(si); si.fMask = SIF_ALL;
				GetScrollInfo(rcPreviewPanel_, SB_VERT, &si);
				int next = rcPreviewScrollPos_;
				switch (LOWORD(wParam))
				{
				case SB_LINEUP: next -= 24; break;
				case SB_LINEDOWN: next += 24; break;
				case SB_PAGEUP: next -= static_cast<int>(si.nPage); break;
				case SB_PAGEDOWN: next += static_cast<int>(si.nPage); break;
				case SB_THUMBTRACK: next = si.nTrackPos; break;
				case SB_THUMBPOSITION: next = si.nTrackPos; break;
			case SB_TOP: next = 0; break;
				case SB_BOTTOM: next = (std::max)(0, rcPreviewContentHeight_ - static_cast<int>(si.nPage)); break;
				default: return 0;
				}
				int maxPos = (std::max)(0, rcPreviewContentHeight_ - static_cast<int>(si.nPage));
				next = (std::max)(0, (std::min)(next, maxPos));
				int delta = rcPreviewScrollPos_ - next;
				ScrollWindowEx(rcPreviewPanel_, 0, delta, nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN | SW_INVALIDATE);
				rcPreviewScrollPos_ = next; SetScrollPos(rcPreviewPanel_, SB_VERT, next, TRUE);
				return 0;
			}
			break;
		}
		case WM_MOUSEWHEEL:
		{
			if (IsWindowVisible(rcPreviewPanel_))
			{
				int delta = GET_WHEEL_DELTA_WPARAM(wParam);
				SendMessageW(window_, WM_VSCROLL, MAKEWPARAM(delta > 0 ? SB_LINEUP : SB_LINEDOWN, 0), reinterpret_cast<LPARAM>(rcPreviewPanel_));
				return 0;
			}
			break;
		}
		case WM_CLOSE:
			DestroyWindow(window_);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcW(window_, message, wParam, lParam);
	}

	// -------------------------------------------------------------------------
	// Responsive Layout Helpers
	// -------------------------------------------------------------------------
	void Application::RecordOriginalRects(HWND parent)
	{
		struct Context { HWND page; std::map<HWND, RECT>* rects; } context{ parent, &originalRects_ };
		EnumChildWindows(window_, [](HWND child, LPARAM value) -> BOOL
		{
			auto& ctx = *reinterpret_cast<Context*>(value);
			if (static_cast<HWND>(GetPropW(child, L"DFCAMCLP_PAGE")) != ctx.page) return TRUE;
			RECT r{};
			GetWindowRect(child, &r);
			MapWindowPoints(HWND_DESKTOP, GetParent(child), reinterpret_cast<POINT*>(&r), 2);
			(*ctx.rects)[child] = r;
			return TRUE;
		}, reinterpret_cast<LPARAM>(&context));
		originalRectsRecorded_ = true;
	}

	void Application::ScalePageControls(HWND page, double scaleX, double scaleY)
	{
		if (!page) return;

		// Scale the page itself to fill the client area
		RECT client{};
		GetClientRect(window_, &client);
		if (page != pageSidebar_) MoveWindow(page, 0, 0, client.right, client.bottom, TRUE);

		// Page controls are children of the main window and tagged with their page.
		bool sidebarPage = page == pageDashboard_ || page == pageRecords_ || page == pageStudentForm_ || page == pageGrades_ || page == pageGradeForm_ ||
			page == pageStudentGrades_ || page == pageAnalytics_ || page == pageAttendance_ || page == pageAttendForm_ || page == pageStudentAttend_ ||
			page == pageRanking_ || page == pageStudentRanking_ || page == pageReportCard_ || page == pageStudentReportCard_ || page == pageDigitalId_ ||
			page == pageMyDigitalId_ || page == pageAdminPortfolio_ || page == pageStudentPortfolio_ || page == pageAchievementForm_ || page == pageActivityLogs_ || page == pageDocumentRequests_ || page == pageLostFound_;
		double pageScaleX = sidebarPage ? contentScaleX_ : scaleX;
		struct Context { HWND page; double sx; double sy; bool anchored; std::map<HWND, RECT>* rects; } context{ page, pageScaleX, scaleY, sidebarPage, &originalRects_ };
		EnumChildWindows(window_, [](HWND child, LPARAM value) -> BOOL
		{
			auto& ctx = *reinterpret_cast<Context*>(value);
			if (static_cast<HWND>(GetPropW(child, L"DFCAMCLP_PAGE")) != ctx.page) return TRUE;
			auto it = ctx.rects->find(child);
			if (it != ctx.rects->end())
			{
				RECT orig = it->second;
				int newX = ctx.anchored
					? 230 + static_cast<int>((orig.left - 230) * ctx.sx)
					: static_cast<int>(orig.left * ctx.sx);
				int newY = static_cast<int>(orig.top * ctx.sy);
				int newW = static_cast<int>((orig.right - orig.left) * ctx.sx);
				int newH = static_cast<int>((orig.bottom - orig.top) * ctx.sy);

				// Keep minimum sizes so controls remain usable
				if (newW < 40) newW = 40;
				if (newH < 20) newH = 20;

				MoveWindow(child, newX, newY, newW, newH, TRUE);
			}
			return TRUE;
		}, reinterpret_cast<LPARAM>(&context));
	}

	void Application::ApplyResponsiveLayout(int newWidth, int newHeight)
	{
		if (!originalRectsRecorded_)
		{
			// Record original positions on first resize
			for (HWND page : { pageLogin_, pageRegister_, pageSetup_, pageDashboard_, pageRecords_, pageStudentForm_, pageGrades_, pageGradeForm_, pageStudentGrades_, pageAnalytics_, pageAttendance_, pageAttendForm_, pageStudentAttend_, pageRanking_, pageStudentRanking_, pageReportCard_, pageStudentReportCard_, pageDigitalId_, pageMyDigitalId_, pageAdminPortfolio_, pageStudentPortfolio_, pageAchievementForm_, pageActivityLogs_, pageDocumentRequests_, pageLostFound_, pageTeacherDashboard_, pageTeacherStudents_, pageTeacherChangePass_, pageTeacherProfile_, pageTeacherRequests_, pageTeacherHistory_, pageTeacherManagement_, pageTeacherForm_, pageAdminApproval_ })
			{
				if (page)
					RecordOriginalRects(page);
			}
			designWidth_ = newWidth;
			designHeight_ = newHeight;
		}

		currentWidth_ = newWidth;
		currentHeight_ = newHeight;

		scaleX_ = static_cast<double>(newWidth) / static_cast<double>(designWidth_);
		scaleY_ = static_cast<double>(newHeight) / static_cast<double>(designHeight_);

		// Clamp scale factors to prevent controls from becoming too small or too large
		if (scaleX_ < 0.5) scaleX_ = 0.5;
		if (scaleY_ < 0.5) scaleY_ = 0.5;
		if (scaleX_ > 2.0) scaleX_ = 2.0;
		if (scaleY_ > 2.0) scaleY_ = 2.0;
		contentScaleX_ = static_cast<double>((std::max)(1, newWidth - 230)) / static_cast<double>((std::max)(1, designWidth_ - 230));
		if (contentScaleX_ < 0.5) contentScaleX_ = 0.5;
		if (contentScaleX_ > 2.0) contentScaleX_ = 2.0;

		for (HWND page : { pageLogin_, pageRegister_, pageSetup_, pageDashboard_, pageRecords_, pageStudentForm_, pageGrades_, pageGradeForm_, pageStudentGrades_, pageAnalytics_, pageAttendance_, pageAttendForm_, pageStudentAttend_, pageRanking_, pageStudentRanking_, pageReportCard_, pageStudentReportCard_, pageDigitalId_, pageMyDigitalId_, pageAdminPortfolio_, pageStudentPortfolio_, pageAchievementForm_, pageActivityLogs_, pageDocumentRequests_, pageLostFound_, pageTeacherDashboard_, pageTeacherStudents_, pageTeacherChangePass_, pageTeacherProfile_, pageTeacherRequests_, pageTeacherHistory_, pageTeacherManagement_, pageTeacherForm_, pageAdminApproval_ })
		{
			ScalePageControls(page, scaleX_, scaleY_);
		}
		ScalePageControls(pageSidebar_, 1.0, scaleY_);
		if (activePage_ == pageDocumentRequests_) LayoutDocumentRequestsPage();
		if (activePage_ == pageDigitalId_ && !digitalIdSelectedStudentId_.empty()) PreviewSelectedDigitalId();
		else if (activePage_ == pageMyDigitalId_ && hasCurrentAccount_ && currentAccount_.role == Role::Student) ShowStudentDigitalIdPage();
		else if (activePage_ == pageAdminPortfolio_ && !portfolioSelectedStudentId_.empty()) RefreshPortfolioView(adminPortfolioView_, portfolioSelectedStudentId_);
		else if (activePage_ == pageStudentPortfolio_ && hasCurrentAccount_ && currentAccount_.role == Role::Student) RefreshPortfolioView(studentPortfolioView_, currentAccount_.linkedStudentId);
	}

	void Application::Cleanup()
	{
		if (adminPortfolioView_.profileBitmap) { DeleteObject(adminPortfolioView_.profileBitmap); adminPortfolioView_.profileBitmap = nullptr; }
		if (studentPortfolioView_.profileBitmap) { DeleteObject(studentPortfolioView_.profileBitmap); studentPortfolioView_.profileBitmap = nullptr; }
		if (digitalIdPreviewBitmap_) { DeleteObject(digitalIdPreviewBitmap_); digitalIdPreviewBitmap_ = nullptr; }
		if (myDigitalIdPreviewBitmap_) { DeleteObject(myDigitalIdPreviewBitmap_); myDigitalIdPreviewBitmap_ = nullptr; }
		db_.Close();
		ClearPreview(nullptr);
		if (regularFont_) DeleteObject(regularFont_);
		if (mediumFont_) DeleteObject(mediumFont_);
		if (headerFont_) DeleteObject(headerFont_);
		if (titleFont_) DeleteObject(titleFont_);
		if (navyBrush_) DeleteObject(navyBrush_);
		if (backgroundBrush_) DeleteObject(backgroundBrush_);
		if (cardBrush_) DeleteObject(cardBrush_);
		if (teacherDarkNavyBrush_) DeleteObject(teacherDarkNavyBrush_);
		if (teacherCardBrush_) DeleteObject(teacherCardBrush_);
		delete loginSchoolPhoto_;
		loginSchoolPhoto_ = nullptr;
		delete loginSchoolLogo_;
		loginSchoolLogo_ = nullptr;
		if (gdiplusToken_) GdiplusShutdown(gdiplusToken_);
		if (comInitialized_) { CoUninitialize(); comInitialized_ = false; }
	}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
	dfcamclp::Application application(instance);
	return application.Run(showCommand);
}
