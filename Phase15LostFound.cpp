// Phase 15: Local Lost & Found management. Uses the shared Phase 13 TXT-backed records.
#include "Phase1App.h"

#include <commctrl.h>
#include <commdlg.h>
#include <filesystem>
#include <algorithm>
#include <cwctype>
#include <vector>
#include <shellapi.h>

#pragma comment(lib, "Comdlg32.lib")
#pragma comment(lib, "Shell32.lib")

namespace dfcamclp
{
namespace
{
    void LF_Page(HWND c, HWND p) { if (c) SetPropW(c, L"DFCAMCLP_PAGE", p); }
    HWND LF_Label(HWND owner, HWND page, int id, const wchar_t* t, int x, int y, int w, int h, HFONT f)
    {
        HWND c=CreateWindowExW(0,L"STATIC",t,WS_CHILD|WS_VISIBLE,x,y,w,h,owner,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        LF_Page(c,page); SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE); return c;
    }
    HWND LF_Edit(HWND owner, HWND page, int id, int x, int y, int w, int h, HFONT f, bool multi=false, bool readonly=false)
    {
        DWORD s=WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOVSCROLL|(multi?(ES_MULTILINE|WS_VSCROLL):ES_AUTOHSCROLL); if(readonly)s|=ES_READONLY;
        HWND c=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",s,x,y,w,h,owner,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        LF_Page(c,page); SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE); return c;
    }
    HWND LF_Button(HWND owner, HWND page, int id, const wchar_t* t, int x, int y, int w, int h, HFONT f)
    {
        HWND c=CreateWindowExW(0,L"BUTTON",t,WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,x,y,w,h,owner,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        LF_Page(c,page); SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE); return c;
    }
    HWND LF_Combo(HWND owner, HWND page, int id, int x, int y, int w, HFONT f, const std::vector<std::wstring>& values)
    {
        HWND c=CreateWindowExW(0,WC_COMBOBOXW,L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST|WS_VSCROLL,x,y,w,220,owner,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        LF_Page(c,page); SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE); for(auto& v:values) SendMessageW(c,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(v.c_str())); if(!values.empty())SendMessageW(c,CB_SETCURSEL,0,0); return c;
    }
    HWND LF_Table(HWND owner, HWND page, int id, int x,int y,int w,int h,HFONT f,const wchar_t** names,const int* widths,int n)
    {
        HWND c=CreateWindowExW(WS_EX_CLIENTEDGE,WC_LISTVIEWW,L"",WS_CHILD|WS_VISIBLE|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS,x,y,w,h,owner,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        LF_Page(c,page); SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE); ListView_SetExtendedListViewStyle(c,LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES|LVS_EX_DOUBLEBUFFER);
        for(int i=0;i<n;++i){LVCOLUMNW col{};col.mask=LVCF_TEXT|LVCF_WIDTH;col.pszText=const_cast<LPWSTR>(names[i]);col.cx=widths[i];ListView_InsertColumn(c,i,&col);} return c;
    }
    std::wstring LF_Text(HWND c)
    {
        if(!c)return {};int n=GetWindowTextLengthW(c);std::wstring s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(c,s.data(),n+1);s.resize(n);return s;
    }
    std::wstring LF_ComboText(HWND c)
    {
        if(!c)return {};int i=static_cast<int>(SendMessageW(c,CB_GETCURSEL,0,0));if(i<0)return {};int n=static_cast<int>(SendMessageW(c,CB_GETLBTEXTLEN,i,0));std::wstring s(static_cast<size_t>(n)+1,L'\0');SendMessageW(c,CB_GETLBTEXT,i,reinterpret_cast<LPARAM>(s.data()));s.resize(n);return s;
    }
    bool LF_Contains(const std::wstring& a,const std::wstring& b){return b.empty()||ToLower(a).find(ToLower(b))!=std::wstring::npos;}
    bool LF_Admin(const Account& a){return a.active&&!a.accountId.empty()&&a.role==Role::Admin;}
    void LF_SetCombo(HWND c,const std::wstring& value){int i=static_cast<int>(SendMessageW(c,CB_FINDSTRINGEXACT,static_cast<WPARAM>(-1),reinterpret_cast<LPARAM>(value.c_str())));if(i>=0)SendMessageW(c,CB_SETCURSEL,i,0);}
}

void Application::BuildLostFoundPage(HWND parent)
{
    LF_Label(window_,parent,15040,L"Lost & Found",250,22,700,38,titleFont_);
    LF_Label(window_,parent,15041,L"Browse campus reports, submit an item report, or review claims.",252,61,850,22,regularFont_);
    LF_Label(window_,parent,15042,L"Search",252,91,70,18,regularFont_); lostFoundSearch_=LF_Edit(window_,parent,IDC_LF_SEARCH,252,111,230,28,regularFont_);
    LF_Label(window_,parent,15043,L"Category",490,91,80,18,regularFont_); lostFoundCategoryFilter_=LF_Combo(window_,parent,IDC_LF_CATEGORY_FILTER,490,111,170,regularFont_,{L"All",L"Electronics",L"School Supplies",L"Personal Belongings",L"Clothing",L"Accessories",L"Other"});
    LF_Label(window_,parent,15044,L"Report type",668,91,90,18,regularFont_); lostFoundTypeFilter_=LF_Combo(window_,parent,IDC_LF_TYPE_FILTER,668,111,140,regularFont_,{L"All",L"Lost",L"Found"});
    LF_Label(window_,parent,15056,L"Status",816,91,70,18,regularFont_); lostFoundStatusFilter_=LF_Combo(window_,parent,IDC_LF_STATUS_FILTER,816,111,180,regularFont_,{L"All",L"Reported",L"Under Review",L"Available",L"Claim Pending",L"Claimed",L"Resolved",L"Archived"});
    const wchar_t* heads[]={L"Item",L"Type",L"Category",L"Location",L"Date",L"Status",L"Student ID",L"Reported by"}; const int widths[]={120,60,130,120,90,110,110,160};
    lostFoundTable_=LF_Table(window_,parent,IDC_LF_TABLE,252,146,920,206,regularFont_,heads,widths,8);
    LF_Label(window_,parent,15045,L"Item details / report form",252,360,350,20,mediumFont_);
    LF_Label(window_,parent,15046,L"Item name",252,383,120,18,regularFont_); lostFoundName_=LF_Edit(window_,parent,IDC_LF_NAME,252,402,210,27,regularFont_);
    LF_Label(window_,parent,15047,L"Category",472,383,100,18,regularFont_); lostFoundCategory_=LF_Combo(window_,parent,IDC_LF_CATEGORY,472,402,180,regularFont_,{L"Electronics",L"School Supplies",L"Personal Belongings",L"Clothing",L"Accessories",L"Other"});
    LF_Label(window_,parent,15048,L"Report type",662,383,100,18,regularFont_); lostFoundType_=LF_Combo(window_,parent,IDC_LF_TYPE,662,402,130,regularFont_,{L"Lost",L"Found"});
    LF_Label(window_,parent,15049,L"Location",802,383,120,18,regularFont_); lostFoundLocation_=LF_Edit(window_,parent,IDC_LF_LOCATION,802,402,180,27,regularFont_);
    LF_Label(window_,parent,15050,L"Incident date (YYYY-MM-DD)",992,383,180,18,regularFont_); lostFoundDate_=LF_Edit(window_,parent,IDC_LF_DATE,992,402,180,27,regularFont_);
    LF_Label(window_,parent,15051,L"Description / identifying details",252,435,280,18,regularFont_); lostFoundDescription_=LF_Edit(window_,parent,IDC_LF_DESCRIPTION,252,455,420,58,regularFont_,true);
    LF_Label(window_,parent,15052,L"Photo",686,435,80,18,regularFont_); lostFoundPhoto_=LF_Edit(window_,parent,IDC_LF_PHOTO,686,455,295,28,regularFont_,false,true); LF_Button(window_,parent,IDC_LF_BROWSE,L"Browse…",990,454,90,29,regularFont_); LF_Button(window_,parent,IDC_LF_OPEN_PHOTO,L"Open photo",1086,454,86,29,regularFont_);
    LF_Button(window_,parent,IDC_LF_SUBMIT,L"Submit report",252,524,150,30,mediumFont_);
    LF_Label(window_,parent,15053,L"Status",252,520,70,18,regularFont_); lostFoundStatus_=LF_Combo(window_,parent,IDC_LF_STATUS,252,539,180,regularFont_,{L"Reported",L"Under Review",L"Available",L"Claim Pending",L"Claimed",L"Resolved",L"Archived"});
    LF_Button(window_,parent,IDC_LF_SAVE,L"Save item changes",446,539,175,30,mediumFont_); LF_Button(window_,parent,IDC_LF_ARCHIVE,L"Archive resolved",631,539,160,30,regularFont_);
    LF_Label(window_,parent,15055,L"Claims",252,576,220,18,regularFont_);
    LF_Label(window_,parent,15057,L"Claim details / review remarks",252,662,320,16,regularFont_);
    const wchar_t* ch[]={L"Claim ID",L"Item ID",L"Claimant",L"Status",L"Submitted",L"Claim details"}; const int cw[]={105,100,125,95,150,345};
    lostFoundClaimsTable_=LF_Table(window_,parent,IDC_LF_CLAIMS,252,596,920,62,regularFont_,ch,cw,6);
    lostFoundClaimDescription_=LF_Edit(window_,parent,IDC_LF_CLAIM_DESC,252,680,620,28,regularFont_); LF_Button(window_,parent,IDC_LF_CLAIM,L"Submit claim",882,680,140,28,mediumFont_);
    lostFoundClaimRemarks_=LF_Edit(window_,parent,IDC_LF_CLAIM_REMARKS,252,680,650,28,regularFont_); LF_Button(window_,parent,IDC_LF_APPROVE,L"Approve",920,680,110,28,regularFont_); LF_Button(window_,parent,IDC_LF_REJECT,L"Reject",1040,680,110,28,regularFont_);
}

void Application::ShowLostFoundPage()
{
    if(!hasCurrentAccount_||(currentAccount_.role!=Role::Admin&&currentAccount_.role!=Role::Student))return;
    ShowPage(pageLostFound_); const bool admin=LF_Admin(currentAccount_);
    for(int id:{IDC_LF_SEARCH,IDC_LF_CATEGORY_FILTER,IDC_LF_TYPE_FILTER,IDC_LF_STATUS_FILTER,IDC_LF_TABLE,IDC_LF_OPEN_PHOTO})ShowWindow(GetDlgItem(window_,id),SW_SHOW);
    for(int id:std::initializer_list<int>{15045,15046,15047,15048,15049,15050,15051,15052,IDC_LF_NAME,IDC_LF_CATEGORY,IDC_LF_TYPE,IDC_LF_LOCATION,IDC_LF_DATE,IDC_LF_DESCRIPTION,IDC_LF_PHOTO,IDC_LF_BROWSE,IDC_LF_SUBMIT,IDC_LF_CLAIM_DESC,IDC_LF_CLAIM,15053,IDC_LF_STATUS,IDC_LF_SAVE,IDC_LF_ARCHIVE,15055,15057,IDC_LF_CLAIMS,IDC_LF_CLAIM_REMARKS,IDC_LF_APPROVE,IDC_LF_REJECT})ShowWindow(GetDlgItem(window_,id),SW_SHOW);
    for(int id:std::initializer_list<int>{IDC_LF_BROWSE,IDC_LF_SUBMIT,IDC_LF_CLAIM})ShowWindow(GetDlgItem(window_,id),admin?SW_HIDE:SW_SHOW);
    for(int id:std::initializer_list<int>{15053,IDC_LF_STATUS,IDC_LF_SAVE,IDC_LF_ARCHIVE,IDC_LF_CLAIM_REMARKS,IDC_LF_APPROVE,IDC_LF_REJECT})ShowWindow(GetDlgItem(window_,id),admin?SW_SHOW:SW_HIDE);
    SetWindowTextW(GetDlgItem(window_,15041),admin?L"Review campus reports and claims. Select a record to inspect details and photos.":L"Browse reports. Submit lost or found items and track your reports and claims.");
    ShowWindow(lostFoundClaimDescription_,admin?SW_HIDE:SW_SHOW); ShowWindow(GetDlgItem(window_,IDC_LF_CLAIM),admin?SW_HIDE:SW_SHOW);
    EnableWindow(lostFoundType_,!admin); EnableWindow(lostFoundClaimDescription_,!admin); ShowWindow(lostFoundClaimRemarks_,admin?SW_SHOW:SW_HIDE); SetWindowTextW(GetDlgItem(window_,15055),admin?L"Claims for selected reports":L"Your submitted claims");
    SetWindowTextW(GetDlgItem(window_,15057),admin?L"Review remarks (required when rejecting)":L"Claim details identifying the found item");
    RefreshLostFound();
}

void Application::RefreshLostFound()
{
    if(!lostFoundTable_||activePage_!=pageLostFound_||!hasCurrentAccount_)return;
    std::wstring error; lostFoundRows_=db_.GetLostFoundItems(currentAccount_,error); ListView_DeleteAllItems(lostFoundTable_);
    if(!error.empty()){MessageBoxW(window_,error.c_str(),L"Lost & Found",MB_ICONERROR);return;}
    const bool admin=LF_Admin(currentAccount_); auto search=LF_Text(lostFoundSearch_), cat=LF_ComboText(lostFoundCategoryFilter_), type=LF_ComboText(lostFoundTypeFilter_), status=LF_ComboText(lostFoundStatusFilter_);
    for(size_t i=0;i<lostFoundRows_.size();++i){const auto&r=lostFoundRows_[i];if(!admin&&(r.status==L"Resolved"||r.status==L"Archived"||r.status==L"Closed")&&r.reportedBy!=currentAccount_.linkedStudentId)continue;if(cat!=L"All"&&!cat.empty()&&cat!=r.category)continue;if(type!=L"All"&&!type.empty()&&type!=r.reportType)continue;if(status!=L"All"&&!status.empty()&&status!=r.status)continue;if(!LF_Contains(r.itemName,search)&&!LF_Contains(r.reporterName,search)&&!LF_Contains(r.reportedBy,search))continue;
        LVITEMW li{};li.mask=LVIF_TEXT|LVIF_PARAM;li.iItem=ListView_GetItemCount(lostFoundTable_);li.pszText=const_cast<LPWSTR>(r.itemName.c_str());li.lParam=static_cast<LPARAM>(i);int row=ListView_InsertItem(lostFoundTable_,&li);std::wstring vals[]={r.reportType,r.category,r.location,r.incidentDate,r.status,r.reportedBy,r.reporterName};for(int c=0;c<7;++c)ListView_SetItemText(lostFoundTable_,row,c+1,const_cast<LPWSTR>(vals[c].c_str()));}
    lostFoundClaimRows_=db_.GetLostFoundClaims(currentAccount_,error);ListView_DeleteAllItems(lostFoundClaimsTable_);if(!error.empty()){MessageBoxW(window_,error.c_str(),L"Lost & Found",MB_ICONERROR);return;}
    for(size_t i=0;i<lostFoundClaimRows_.size();++i){auto&r=lostFoundClaimRows_[i];LVITEMW li{};li.mask=LVIF_TEXT|LVIF_PARAM;li.iItem=static_cast<int>(i);li.pszText=const_cast<LPWSTR>(r.claimId.c_str());li.lParam=static_cast<LPARAM>(i);int row=ListView_InsertItem(lostFoundClaimsTable_,&li);std::wstring vals[]={r.itemId,r.claimantName,r.status,r.submittedAt,r.claimDescription};for(int c=0;c<5;++c)ListView_SetItemText(lostFoundClaimsTable_,row,c+1,const_cast<LPWSTR>(vals[c].c_str()));}
}

void Application::LoadSelectedLostFound()
{
    int row=ListView_GetNextItem(lostFoundTable_,-1,LVNI_SELECTED);if(row<0)return;LVITEMW li{};li.mask=LVIF_PARAM;li.iItem=row;if(!ListView_GetItem(lostFoundTable_,&li))return;size_t i=static_cast<size_t>(li.lParam);if(i>=lostFoundRows_.size())return;const auto&r=lostFoundRows_[i];
    SetWindowTextW(lostFoundName_,r.itemName.c_str());LF_SetCombo(lostFoundCategory_,r.category);LF_SetCombo(lostFoundType_,r.reportType);SetWindowTextW(lostFoundLocation_,r.location.c_str());SetWindowTextW(lostFoundDate_,r.incidentDate.c_str());SetWindowTextW(lostFoundDescription_,r.description.c_str());SetWindowTextW(lostFoundPhoto_,r.imagePath.c_str());LF_SetCombo(lostFoundStatus_,r.status);
}

void Application::SubmitLostFoundReport()
{
    if(!hasCurrentAccount_||currentAccount_.role!=Role::Student)return;
    LostFoundRecord r;r.itemName=LF_Text(lostFoundName_);r.category=LF_ComboText(lostFoundCategory_);r.reportType=LF_ComboText(lostFoundType_);r.location=LF_Text(lostFoundLocation_);r.incidentDate=LF_Text(lostFoundDate_);r.description=LF_Text(lostFoundDescription_);
    std::filesystem::path copiedPhoto;auto photo=LF_Text(lostFoundPhoto_);if(!photo.empty())try{std::filesystem::path source(photo),dir=std::filesystem::path(db_.Path())/L"uploads"/L"lost_found";std::filesystem::create_directories(dir);auto ext=source.extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),towlower);if(ext!=L".jpg"&&ext!=L".jpeg"&&ext!=L".png"&&ext!=L".bmp"&&ext!=L".gif"){MessageBoxW(window_,L"Choose a JPG, PNG, BMP, or GIF photo.",L"Lost & Found",MB_ICONWARNING);return;}auto name=NewId()+ext;copiedPhoto=dir/name;if(!CopyFileW(source.c_str(),copiedPhoto.c_str(),TRUE)){MessageBoxW(window_,L"The selected photo could not be copied into the local data folder.",L"Lost & Found",MB_ICONERROR);return;}r.imagePath=(std::filesystem::path(L"uploads")/L"lost_found"/name).wstring();}catch(...){MessageBoxW(window_,L"The selected photo could not be saved locally.",L"Lost & Found",MB_ICONERROR);return;}
    std::wstring error;if(!db_.AddLostFoundItem(r,currentAccount_,error)){if(!copiedPhoto.empty()){std::error_code ignored;std::filesystem::remove(copiedPhoto,ignored);}MessageBoxW(window_,error.c_str(),L"Lost & Found",MB_ICONWARNING);return;}RecordActivity(currentAccount_,L"Submitted lost-and-found report",L"Lost & Found",L"Report ID: "+r.itemId);MessageBoxW(window_,L"Your report was submitted.",L"Lost & Found",MB_ICONINFORMATION);SetWindowTextW(lostFoundName_,L"");SetWindowTextW(lostFoundDescription_,L"");SetWindowTextW(lostFoundLocation_,L"");SetWindowTextW(lostFoundPhoto_,L"");RefreshLostFound();
}

void Application::SubmitLostFoundClaim()
{
    if(!hasCurrentAccount_||currentAccount_.role!=Role::Student)return;int row=ListView_GetNextItem(lostFoundTable_,-1,LVNI_SELECTED);if(row<0){MessageBoxW(window_,L"Select a Found item first.",L"Lost & Found",MB_ICONINFORMATION);return;}LVITEMW li{};li.mask=LVIF_PARAM;li.iItem=row;ListView_GetItem(lostFoundTable_,&li);if(static_cast<size_t>(li.lParam)>=lostFoundRows_.size())return;
    LostFoundClaimRecord c;c.itemId=lostFoundRows_[li.lParam].itemId;c.claimDescription=LF_Text(lostFoundClaimDescription_);std::wstring error;if(!db_.AddLostFoundClaim(c,currentAccount_,error)){MessageBoxW(window_,error.c_str(),L"Lost & Found",MB_ICONWARNING);return;}RecordActivity(currentAccount_,L"Submitted lost-and-found claim",L"Lost & Found",L"Claim ID: "+c.claimId+L"; item ID: "+c.itemId);MessageBoxW(window_,L"Your claim was submitted for administrator review.",L"Lost & Found",MB_ICONINFORMATION);SetWindowTextW(lostFoundClaimDescription_,L"");RefreshLostFound();
}

void Application::SaveLostFoundItem()
{
    if(!hasCurrentAccount_||!LF_Admin(currentAccount_))return;int row=ListView_GetNextItem(lostFoundTable_,-1,LVNI_SELECTED);if(row<0)return;LVITEMW li{};li.mask=LVIF_PARAM;li.iItem=row;ListView_GetItem(lostFoundTable_,&li);if(static_cast<size_t>(li.lParam)>=lostFoundRows_.size())return;auto r=lostFoundRows_[li.lParam];auto next=LF_ComboText(lostFoundStatus_);if(next!=r.status&&MessageBoxW(window_,(L"Change status from "+r.status+L" to "+next+L"?").c_str(),L"Confirm status change",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    r.itemName=LF_Text(lostFoundName_);r.category=LF_ComboText(lostFoundCategory_);r.description=LF_Text(lostFoundDescription_);r.location=LF_Text(lostFoundLocation_);r.incidentDate=LF_Text(lostFoundDate_);r.status=next;std::wstring error;if(!db_.UpdateLostFoundItem(r,currentAccount_,error)){MessageBoxW(window_,error.c_str(),L"Lost & Found",MB_ICONWARNING);return;}RecordActivity(currentAccount_,L"Updated lost-and-found report",L"Lost & Found",L"Report ID: "+r.itemId+L"; status: "+r.status);RefreshLostFound();
}

void Application::ReviewLostFoundClaim(bool approve)
{
    if(!hasCurrentAccount_||!LF_Admin(currentAccount_))return;int row=ListView_GetNextItem(lostFoundClaimsTable_,-1,LVNI_SELECTED);if(row<0){MessageBoxW(window_,L"Select a claim first.",L"Lost & Found",MB_ICONINFORMATION);return;}LVITEMW li{};li.mask=LVIF_PARAM;li.iItem=row;ListView_GetItem(lostFoundClaimsTable_,&li);if(static_cast<size_t>(li.lParam)>=lostFoundClaimRows_.size())return;auto c=lostFoundClaimRows_[li.lParam];if(MessageBoxW(window_,approve?L"Approve this claim and mark the found item Claimed?":L"Reject this claim? Enter the reason in the remarks box first.",L"Confirm claim review",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;c.status=approve?L"Approved":L"Rejected";c.verificationRemarks=LF_Text(lostFoundClaimRemarks_);if(!approve&&c.verificationRemarks.empty()){MessageBoxW(window_,L"Enter a reason before rejecting a claim.",L"Lost & Found",MB_ICONWARNING);return;}std::wstring error;if(!db_.UpdateLostFoundClaim(c,currentAccount_,error)){MessageBoxW(window_,error.c_str(),L"Lost & Found",MB_ICONWARNING);return;}RecordActivity(currentAccount_,approve?L"Approved lost-and-found claim":L"Rejected lost-and-found claim",L"Lost & Found",L"Claim ID: "+c.claimId+L"; item ID: "+c.itemId);if(approve)RecordActivity(currentAccount_,L"Marked found item Claimed",L"Lost & Found",L"Item ID: "+c.itemId+L"; claim ID: "+c.claimId);RefreshLostFound();
}

void Application::ArchiveLostFoundItem()
{
    if(!hasCurrentAccount_||!LF_Admin(currentAccount_))return;int row=ListView_GetNextItem(lostFoundTable_,-1,LVNI_SELECTED);if(row<0)return;LVITEMW li{};li.mask=LVIF_PARAM;li.iItem=row;ListView_GetItem(lostFoundTable_,&li);if(static_cast<size_t>(li.lParam)>=lostFoundRows_.size())return;auto r=lostFoundRows_[li.lParam];if(r.status!=L"Resolved"){MessageBoxW(window_,L"Only resolved reports can be archived.",L"Lost & Found",MB_ICONWARNING);return;}if(MessageBoxW(window_,L"Archive this resolved report?",L"Confirm archive",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;r.status=L"Archived";std::wstring error;if(!db_.UpdateLostFoundItem(r,currentAccount_,error)){MessageBoxW(window_,error.c_str(),L"Lost & Found",MB_ICONWARNING);return;}RecordActivity(currentAccount_,L"Archived lost-and-found report",L"Lost & Found",L"Report ID: "+r.itemId);RefreshLostFound();
}

void Application::BrowseLostFoundPhoto()
{
    if(!hasCurrentAccount_||currentAccount_.role!=Role::Student)return;wchar_t path[32768]{};OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=window_;ofn.lpstrFilter=L"Image files\0*.jpg;*.jpeg;*.png;*.bmp;*.gif\0All files\0*.*\0";ofn.lpstrFile=path;ofn.nMaxFile=32768;ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;if(GetOpenFileNameW(&ofn))SetWindowTextW(lostFoundPhoto_,path);
}

void Application::OpenLostFoundPhoto()
{
    int row=ListView_GetNextItem(lostFoundTable_,-1,LVNI_SELECTED);if(row<0)return;LVITEMW li{};li.mask=LVIF_PARAM;li.iItem=row;ListView_GetItem(lostFoundTable_,&li);if(static_cast<size_t>(li.lParam)>=lostFoundRows_.size())return;auto p=std::filesystem::path(lostFoundRows_[li.lParam].imagePath);if(p.empty())return;if(p.is_relative())p=std::filesystem::path(db_.Path())/p;if(!std::filesystem::exists(p)){MessageBoxW(window_,L"The locally stored photo is missing.",L"Lost & Found",MB_ICONWARNING);return;}ShellExecuteW(window_,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}
}
