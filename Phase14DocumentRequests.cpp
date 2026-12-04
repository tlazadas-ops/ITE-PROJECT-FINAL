// Phase 14: Local Document Request Management UI, backed by the Phase 13 TXT data layer.
#include "Phase1App.h"

#include <commctrl.h>
#include <algorithm>
#include <cwctype>
#include <initializer_list>
#include <vector>

namespace dfcamclp
{
    namespace
    {
        bool DR_IsProcessor(const Account& account)
        {
            return account.active && !account.accountId.empty() &&
                (account.role == Role::Admin || account.role == Role::Registrar);
        }

        void DR_SetPage(HWND control, HWND page)
        {
            SetPropW(control, L"DFCAMCLP_PAGE", page);
        }

        HWND DR_Label(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
        {
            HWND control = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h,
                owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
            DR_SetPage(control, page);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            return control;
        }

        HWND DR_Edit(HWND owner, HWND page, int id, int x, int y, int w, int h, HFONT font, bool multiline = false, bool readOnly = false)
        {
            DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOVSCROLL;
            style |= multiline ? (ES_MULTILINE | WS_VSCROLL) : ES_AUTOHSCROLL;
            if (readOnly) style |= ES_READONLY;
            HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", style, x, y, w, h,
                owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
            DR_SetPage(control, page);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            return control;
        }

        HWND DR_Button(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
        {
            HWND control = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, y, w, h,
                owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
            DR_SetPage(control, page);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            return control;
        }

        HWND DR_Combo(HWND owner, HWND page, int id, int x, int y, int w, HFONT font,
            const std::vector<std::wstring>& values)
        {
            HWND control = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                x, y, w, 220, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
            DR_SetPage(control, page);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            for (const auto& value : values) SendMessageW(control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value.c_str()));
            if (!values.empty()) SendMessageW(control, CB_SETCURSEL, 0, 0);
            return control;
        }

        std::wstring DR_Text(HWND owner, int id)
        {
            HWND control = GetDlgItem(owner, id);
            if (!control) return {};
            int length = GetWindowTextLengthW(control);
            std::wstring value(static_cast<size_t>(length) + 1, L'\0');
            GetWindowTextW(control, value.data(), length + 1);
            value.resize(length);
            return value;
        }

        std::wstring DR_ComboText(HWND combo)
        {
            if (!combo) return {};
            int selected = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
            if (selected < 0) return {};
            int length = static_cast<int>(SendMessageW(combo, CB_GETLBTEXTLEN, selected, 0));
            std::wstring value(static_cast<size_t>(length) + 1, L'\0');
            SendMessageW(combo, CB_GETLBTEXT, selected, reinterpret_cast<LPARAM>(value.data()));
            value.resize(length);
            return value;
        }

        bool DR_HasNonWhitespace(const std::wstring& value)
        {
            return std::any_of(value.begin(), value.end(), [](wchar_t character) { return iswspace(character) == 0; });
        }

        void DR_SetComboText(HWND combo, const std::wstring& value)
        {
            if (!combo) return;
            int index = static_cast<int>(SendMessageW(combo, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(value.c_str())));
            if (index >= 0) SendMessageW(combo, CB_SETCURSEL, index, 0);
        }

        HWND DR_Table(HWND owner, HWND page, int id, int x, int y, int w, int h, HFONT font)
        {
            HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                x, y, w, h, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
            DR_SetPage(control, page);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            ListView_SetExtendedListViewStyle(control, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
            const wchar_t* headings[] = { L"Request ID", L"Student ID", L"Student Name", L"Document Type", L"Request Date", L"Status", L"Processed By", L"Date Processed", L"Date Released" };
            const int widths[] = { 100, 90, 120, 155, 95, 105, 105, 135, 135 };
            for (int i = 0; i < 9; ++i)
            {
                LVCOLUMNW column{};
                column.mask = LVCF_TEXT | LVCF_WIDTH;
                column.pszText = const_cast<LPWSTR>(headings[i]);
                column.cx = widths[i];
                ListView_InsertColumn(control, i, &column);
            }
            return control;
        }
    }

    void Application::BuildDocumentRequestsPage(HWND parent)
    {
        DR_Label(window_, parent, 13010, L"Document Requests", 255, 28, 700, 38, titleFont_);
        DR_Label(window_, parent, 13011,
            L"Submit a request for an official school document and track its local processing status.",
            260, 72, 850, 24, regularFont_);

        DR_Label(window_, parent, 13012, L"Document type", 260, 108, 260, 20, regularFont_);
        documentRequestType_ = DR_Combo(window_, parent, IDC_DOCREQ_TYPE, 260, 130, 330, regularFont_,
            { L"Certificate of Enrollment", L"Certificate of Good Moral", L"Transcript of Records Request", L"Grade Certification" });
        DR_Label(window_, parent, 13013, L"Purpose", 610, 108, 460, 20, regularFont_);
        documentRequestPurpose_ = DR_Edit(window_, parent, IDC_DOCREQ_PURPOSE, 610, 130, 500, 56, regularFont_, true);
        DR_Button(window_, parent, IDC_DOCREQ_SUBMIT, L"Submit Request", 260, 198, 180, 34, mediumFont_);
        DR_Label(window_, parent, 13014, L"Your submitted requests", 260, 247, 600, 26, headerFont_);

        DR_Label(window_, parent, 13015, L"Request review status", 260, 544, 220, 20, regularFont_);
        documentRequestStatus_ = DR_Combo(window_, parent, IDC_DOCREQ_STATUS, 260, 566, 240, regularFont_,
            { L"Pending", L"Processing", L"Ready for Release", L"Released", L"Rejected" });
        DR_Label(window_, parent, 13016, L"Admin remarks", 520, 544, 400, 20, regularFont_);
        documentRequestRemarks_ = DR_Edit(window_, parent, IDC_DOCREQ_REMARKS, 520, 566, 400, 34, regularFont_);
        DR_Button(window_, parent, IDC_DOCREQ_UPDATE, L"Save Review", 940, 566, 170, 34, mediumFont_);

        DR_Label(window_, parent, 13017, L"Search student name or ID", 260, 103, 240, 20, regularFont_);
        documentRequestSearch_ = DR_Edit(window_, parent, IDC_DOCREQ_SEARCH, 260, 124, 230, 30, regularFont_);
        DR_Label(window_, parent, 13018, L"Document type", 505, 103, 180, 20, regularFont_);
        documentRequestTypeFilter_ = DR_Combo(window_, parent, IDC_DOCREQ_FILTER_TYPE, 505, 124, 225, regularFont_,
            { L"All document types", L"Certificate of Enrollment", L"Certificate of Good Moral", L"Transcript of Records Request", L"Grade Certification" });
        DR_Label(window_, parent, 13019, L"Status", 745, 103, 100, 20, regularFont_);
        documentRequestStatusFilter_ = DR_Combo(window_, parent, IDC_DOCREQ_FILTER_STATUS, 745, 124, 190, regularFont_,
            { L"All statuses", L"Pending", L"Processing", L"Ready for Release", L"Released", L"Rejected" });
        DR_Button(window_, parent, IDC_DOCREQ_CLEAR_FILTERS, L"Clear", 950, 124, 120, 30, regularFont_);
        documentRequestTable_ = DR_Table(window_, parent, IDC_DOCREQ_TABLE, 260, 280, 850, 235, regularFont_);
        DR_Label(window_, parent, 13020, L"Selected request details", 260, 519, 500, 20, regularFont_);
        documentRequestDetails_ = DR_Edit(window_, parent, IDC_DOCREQ_DETAILS, 260, 540, 850, 82, regularFont_, true, true);
        documentRequestEmpty_ = DR_Label(window_, parent, IDC_DOCREQ_EMPTY, L"No document requests are available.", 275, 294, 500, 24, mediumFont_);
    }

    void Application::ShowDocumentRequestsPage()
    {
        if (!hasCurrentAccount_ || (currentAccount_.role != Role::Admin && currentAccount_.role != Role::Registrar && currentAccount_.role != Role::Student)) return;
        ShowPage(pageDocumentRequests_);
        const bool admin = DR_IsProcessor(currentAccount_);
        for (int id : std::initializer_list<int>{ 13012, 13013, IDC_DOCREQ_TYPE, IDC_DOCREQ_PURPOSE, IDC_DOCREQ_SUBMIT, 13014 })
            ShowWindow(GetDlgItem(window_, id), admin ? SW_HIDE : SW_SHOW);
        for (int id : std::initializer_list<int>{ 13015, 13016, IDC_DOCREQ_STATUS, IDC_DOCREQ_REMARKS, IDC_DOCREQ_UPDATE })
            ShowWindow(GetDlgItem(window_, id), admin ? SW_SHOW : SW_HIDE);
        for (int id : std::initializer_list<int>{ 13017, 13018, 13019, IDC_DOCREQ_SEARCH, IDC_DOCREQ_FILTER_TYPE, IDC_DOCREQ_FILTER_STATUS, IDC_DOCREQ_CLEAR_FILTERS })
            ShowWindow(GetDlgItem(window_, id), admin ? SW_SHOW : SW_HIDE);
        SetWindowTextW(GetDlgItem(window_, 13011), admin
            ? L"Review student requests, update their status, and provide administrative remarks."
            : L"Submit a request for an official school document and track its local processing status.");
        SetWindowTextW(GetDlgItem(window_, 13014), admin ? L"All document requests" : L"Your submitted requests");
        LayoutDocumentRequestsPage();
        ShowWindow(documentRequestDetails_, SW_SHOW);
        RefreshDocumentRequests();
        RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    // The generic proportional scaler preserves old fixed rectangles, which made
    // these controls collide at small heights and run past the right edge at the
    // application's minimum width. Lay this page out from the live client area.
    void Application::LayoutDocumentRequestsPage()
    {
        if (!window_ || !pageDocumentRequests_ || activePage_ != pageDocumentRequests_ || !hasCurrentAccount_) return;

        RECT client{};
        GetClientRect(window_, &client);
        const int left = 254;
        const int rightMargin = 24;
        const int gap = 16;
        const int width = (std::max)(320, static_cast<int>(client.right) - left - rightMargin);
        const int bottom = (std::max)(560, static_cast<int>(client.bottom));
        const bool admin = DR_IsProcessor(currentAccount_);

        for (int id : std::initializer_list<int>{ 13012, 13013, IDC_DOCREQ_TYPE, IDC_DOCREQ_PURPOSE, IDC_DOCREQ_SUBMIT, 13014 })
            ShowWindow(GetDlgItem(window_, id), admin ? SW_HIDE : SW_SHOW);
        for (int id : std::initializer_list<int>{ 13015, 13016, IDC_DOCREQ_STATUS, IDC_DOCREQ_REMARKS, IDC_DOCREQ_UPDATE,
            13017, 13018, 13019, IDC_DOCREQ_SEARCH, IDC_DOCREQ_FILTER_TYPE, IDC_DOCREQ_FILTER_STATUS, IDC_DOCREQ_CLEAR_FILTERS })
            ShowWindow(GetDlgItem(window_, id), admin ? SW_SHOW : SW_HIDE);

        auto place = [](HWND control, int x, int y, int w, int h)
        {
            if (control && IsWindow(control)) MoveWindow(control, x, y, (std::max)(1, w), (std::max)(1, h), TRUE);
        };
        auto item = [&](int id) { return GetDlgItem(window_, id); };
        place(item(13010), left - 4, 28, width, 40);
        place(item(13011), left, 72, width, 24);

        if (!admin)
        {
            const bool sideBySide = width >= 850;
            int tableY = 0;
            if (sideBySide)
            {
                const int typeWidth = (std::min)(330, (width - gap) * 2 / 5);
                const int purposeX = left + typeWidth + gap;
                const int purposeWidth = width - typeWidth - gap;
                place(item(13012), left, 108, typeWidth, 20);
                place(documentRequestType_, left, 131, typeWidth, 220);
                place(item(13013), purposeX, 108, purposeWidth, 20);
                place(documentRequestPurpose_, purposeX, 131, purposeWidth, 56);
                place(item(IDC_DOCREQ_SUBMIT), left, 198, 180, 34);
                place(item(13014), left, 247, width, 26);
                tableY = 280;
            }
            else
            {
                place(item(13012), left, 108, width, 20);
                place(documentRequestType_, left, 131, width, 220);
                place(item(13013), left, 171, width, 20);
                place(documentRequestPurpose_, left, 194, width, 56);
                place(item(IDC_DOCREQ_SUBMIT), left, 260, 180, 34);
                place(item(13014), left, 308, width, 26);
                tableY = 340;
            }

            const int reviewBlock = 126;
            const int tableHeight = (std::max)(130, bottom - tableY - reviewBlock);
            const int detailLabelY = tableY + tableHeight + 10;
            const int detailEditY = detailLabelY + 22;
            const int detailHeight = (std::max)(52, (std::min)(90, bottom - detailEditY - 18));
            place(documentRequestTable_, left, tableY, width, tableHeight);
            place(item(13020), left, detailLabelY, width, 20);
            place(documentRequestDetails_, left, detailEditY, width, detailHeight);
            place(documentRequestEmpty_, left + 15, tableY + 34, width - 30, 24);
            return;
        }

        // Admin filters use two balanced rows when the client is too narrow for
        // the original single-row layout. Clear stays alongside the search field.
        const bool compact = width < 1000;
        if (!compact)
        {
            const int searchWidth = (std::max)(180, width / 4 - 12);
            const int typeX = left + searchWidth + 14;
            const int typeWidth = (width - searchWidth - gap * 2) * 3 / 5;
            const int statusX = typeX + typeWidth + gap;
            const int statusWidth = (std::max)(150, width - (statusX - left) - 135);
            place(item(13017), left, 103, searchWidth, 20);
            place(documentRequestSearch_, left, 126, searchWidth, 30);
            place(item(13018), typeX, 103, typeWidth, 20);
            place(documentRequestTypeFilter_, typeX, 126, typeWidth, 220);
            place(item(13019), statusX, 103, statusWidth, 20);
            place(documentRequestStatusFilter_, statusX, 126, statusWidth, 220);
            place(item(IDC_DOCREQ_CLEAR_FILTERS), left + width - 120, 126, 120, 30);
        }
        else
        {
            const int clearWidth = 112;
            const int searchWidth = width - clearWidth - gap;
            const int colGap = 14;
            const int colWidth = (width - colGap) / 2;
            place(item(13017), left, 98, searchWidth, 20);
            place(documentRequestSearch_, left, 121, searchWidth, 30);
            place(item(IDC_DOCREQ_CLEAR_FILTERS), left + width - clearWidth, 121, clearWidth, 30);
            place(item(13018), left, 159, colWidth, 20);
            place(documentRequestTypeFilter_, left, 182, colWidth, 220);
            place(item(13019), left + colWidth + colGap, 159, colWidth, 20);
            place(documentRequestStatusFilter_, left + colWidth + colGap, 182, colWidth, 220);
        }

        const int tableY = compact ? 225 : 172;
        const int reviewLabelY = bottom - 92;
        const int detailLabelY = reviewLabelY - 96;
        const int tableHeight = (std::max)(125, (std::min)(300, detailLabelY - tableY - 18));
        const int detailY = tableY + tableHeight + 30;
        const int reviewControlY = reviewLabelY + 23;
        place(documentRequestTable_, left, tableY, width, tableHeight);
        place(item(13020), left, tableY + tableHeight + 8, width, 20);
        place(documentRequestDetails_, left, detailY, width,
            (std::max)(55, (std::min)(110, reviewLabelY - detailY - 12)));
        place(item(13015), left, reviewLabelY, 240, 20);
        place(documentRequestStatus_, left, reviewControlY, (std::min)(260, width / 3), 220);
        const int remarksX = left + (std::min)(260, width / 3) + gap;
        const int buttonWidth = 145;
        const int remarksWidth = (std::max)(120, width - (remarksX - left) - buttonWidth - gap);
        place(item(13016), remarksX, reviewLabelY, remarksWidth, 20);
        place(documentRequestRemarks_, remarksX, reviewControlY, remarksWidth, 34);
        place(item(IDC_DOCREQ_UPDATE), left + width - buttonWidth, reviewControlY, buttonWidth, 34);
        place(documentRequestEmpty_, left + 15, tableY + 34, width - 30, 24);
    }

    void Application::RefreshDocumentRequests()
    {
        if (!documentRequestTable_ || !hasCurrentAccount_ || activePage_ != pageDocumentRequests_) return;
        std::wstring error;
        documentRequestRows_ = db_.GetDocumentRequests(currentAccount_, error);
        ListView_DeleteAllItems(documentRequestTable_);
        if (!error.empty())
        {
            MessageBoxW(window_, error.c_str(), L"Document Requests", MB_ICONERROR);
            return;
        }
        const bool admin = DR_IsProcessor(currentAccount_);
        std::wstring search = ToLower(DR_Text(window_, IDC_DOCREQ_SEARCH));
        std::wstring typeFilter = DR_ComboText(documentRequestTypeFilter_);
        std::wstring statusFilter = DR_ComboText(documentRequestStatusFilter_);
        if (typeFilter == L"All document types") typeFilter.clear();
        if (statusFilter == L"All statuses") statusFilter.clear();
        size_t visibleCount = 0;
        for (size_t i = 0; i < documentRequestRows_.size(); ++i)
        {
            const auto& record = documentRequestRows_[i];
            if (admin && (!search.empty() && ToLower(record.studentName).find(search) == std::wstring::npos && ToLower(record.studentId).find(search) == std::wstring::npos)) continue;
            if (admin && !typeFilter.empty() && ToLower(record.documentType) != ToLower(typeFilter)) continue;
            if (admin && !statusFilter.empty() && ToLower(record.status) != ToLower(statusFilter)) continue;
            std::wstring id = record.requestId;
            if (id.size() > 12) id = id.substr(0, 8) + L"..." + id.substr(id.size() - 4);
            LVITEMW row{};
            row.mask = LVIF_TEXT | LVIF_PARAM;
            row.iItem = static_cast<int>(visibleCount++);
            row.lParam = static_cast<LPARAM>(i);
            row.pszText = id.data();
            int inserted = ListView_InsertItem(documentRequestTable_, &row);
            if (inserted < 0) continue;
            ListView_SetItemText(documentRequestTable_, inserted, 1, const_cast<LPWSTR>(record.studentId.c_str()));
            ListView_SetItemText(documentRequestTable_, inserted, 2, const_cast<LPWSTR>(record.studentName.c_str()));
            ListView_SetItemText(documentRequestTable_, inserted, 3, const_cast<LPWSTR>(record.documentType.c_str()));
            ListView_SetItemText(documentRequestTable_, inserted, 4, const_cast<LPWSTR>(record.requestDate.c_str()));
            ListView_SetItemText(documentRequestTable_, inserted, 5, const_cast<LPWSTR>(record.status.c_str()));
            ListView_SetItemText(documentRequestTable_, inserted, 6, const_cast<LPWSTR>(record.processedBy.c_str()));
            ListView_SetItemText(documentRequestTable_, inserted, 7, const_cast<LPWSTR>(record.processedAt.c_str()));
            ListView_SetItemText(documentRequestTable_, inserted, 8, const_cast<LPWSTR>(record.releasedAt.c_str()));
        }
        bool empty = visibleCount == 0;
        SetWindowTextW(documentRequestEmpty_, admin && !documentRequestRows_.empty()
            ? L"No requests match the current search and filters."
            : (admin ? L"No document requests have been submitted." : L"You have not submitted any document requests yet."));
        ShowWindow(documentRequestEmpty_, empty ? SW_SHOW : SW_HIDE);
        SetWindowTextW(documentRequestDetails_, L"Select a request to view its purpose, remarks, and full processing history.");
    }

    void Application::LoadSelectedDocumentRequestForReview()
    {
        if (!documentRequestTable_ || !hasCurrentAccount_ ||
            (currentAccount_.role != Role::Admin && currentAccount_.role != Role::Registrar && currentAccount_.role != Role::Student)) return;
        int rowIndex = ListView_GetNextItem(documentRequestTable_, -1, LVNI_SELECTED);
        if (rowIndex < 0) return;
        LVITEMW row{};
        row.mask = LVIF_PARAM;
        row.iItem = rowIndex;
        if (!ListView_GetItem(documentRequestTable_, &row)) return;
        size_t index = static_cast<size_t>(row.lParam);
        if (index >= documentRequestRows_.size()) return;
        const auto& record = documentRequestRows_[index];
        std::wstring detail = L"Request ID: " + record.requestId + L"    Document type: " + record.documentType + L"\r\nPurpose: " + record.purpose +
            L"\r\nAdmin remarks: " + (record.remarks.empty() ? L"None" : record.remarks) +
            L"\r\nSubmitted: " + record.submittedAt + L"    Last updated: " + record.updatedAt +
            L"\r\nProcessed by: " + (record.processedBy.empty() ? L"Not yet processed" : record.processedBy) +
            L"    Date processed: " + (record.processedAt.empty() ? L"Not yet processed" : record.processedAt) +
            L"    Date released: " + (record.releasedAt.empty() ? L"Not released" : record.releasedAt);
        SetWindowTextW(documentRequestDetails_, detail.c_str());
        if (DR_IsProcessor(currentAccount_))
        {
            DR_SetComboText(documentRequestStatus_, record.status);
            SetWindowTextW(documentRequestRemarks_, record.remarks.c_str());
        }
    }

    void Application::SubmitDocumentRequest()
    {
        if (!hasCurrentAccount_ || currentAccount_.role != Role::Student || activePage_ != pageDocumentRequests_) return;
        DocumentRequestRecord request;
        request.documentType = DR_ComboText(documentRequestType_);
        request.purpose = DR_Text(window_, IDC_DOCREQ_PURPOSE);
        std::wstring error;
        if (!db_.AddDocumentRequest(request, currentAccount_, error))
        {
            MessageBoxW(window_, error.c_str(), L"Document Request", MB_ICONWARNING);
            return;
        }
        RecordActivity(currentAccount_, L"Request submitted", L"Document Requests",
            L"Request ID: " + request.requestId + L"; Document: " + request.documentType);
        SetWindowTextW(documentRequestPurpose_, L"");
        MessageBoxW(window_, L"Your document request was submitted. You can track its status in this list.", L"Request Submitted", MB_ICONINFORMATION);
        RefreshDocumentRequests();
    }

    void Application::SaveDocumentRequestReview()
    {
        if (!hasCurrentAccount_ || !DR_IsProcessor(currentAccount_) || activePage_ != pageDocumentRequests_) return;
        int rowIndex = ListView_GetNextItem(documentRequestTable_, -1, LVNI_SELECTED);
        if (rowIndex < 0)
        {
            MessageBoxW(window_, L"Select a document request to review.", L"Document Requests", MB_ICONINFORMATION);
            return;
        }
        LVITEMW row{};
        row.mask = LVIF_PARAM;
        row.iItem = rowIndex;
        if (!ListView_GetItem(documentRequestTable_, &row)) return;
        size_t index = static_cast<size_t>(row.lParam);
        if (index >= documentRequestRows_.size()) return;
        DocumentRequestRecord request = documentRequestRows_[index];
        request.status = DR_ComboText(documentRequestStatus_);
        request.remarks = DR_Text(window_, IDC_DOCREQ_REMARKS);
        const std::wstring oldStatus = documentRequestRows_[index].status;
        if (request.status == L"Rejected" && !DR_HasNonWhitespace(request.remarks))
        {
            MessageBoxW(window_, L"Enter an explanation in Admin remarks before rejecting this request.", L"Rejection Explanation Required", MB_ICONWARNING);
            return;
        }
        if (ToLower(request.status) != ToLower(oldStatus))
        {
            std::wstring prompt = L"Change request " + request.requestId + L" from " + oldStatus + L" to " + request.status + L"?";
            if (MessageBoxW(window_, prompt.c_str(), L"Confirm Request Status", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        }
        std::wstring error;
        if (!db_.UpdateDocumentRequest(request, currentAccount_, error))
        {
            MessageBoxW(window_, error.c_str(), L"Document Request Review", MB_ICONWARNING);
            return;
        }
        std::wstring action = L"Updated document request remarks";
        if (ToLower(request.status) != ToLower(oldStatus))
        {
            if (request.status == L"Processing") action = L"Request started processing";
            else if (request.status == L"Ready for Release") action = L"Request marked ready";
            else if (request.status == L"Released") action = L"Request released";
            else if (request.status == L"Rejected") action = L"Request rejected";
        }
        RecordActivity(currentAccount_, action, L"Document Requests",
            L"Request ID: " + request.requestId + L"; Document: " + request.documentType + L"; Status: " + request.status);
        RefreshDocumentRequests();
        MessageBoxW(window_, L"The document request review was saved.", L"Document Requests", MB_ICONINFORMATION);
    }
}
