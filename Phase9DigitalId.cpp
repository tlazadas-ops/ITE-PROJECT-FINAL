// DFCAMCLP - Phase 9: Digital student IDs and QR references
#include "Phase1App.h"
#include "qrcodegen.hpp"

#include <commctrl.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cwctype>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

using namespace Gdiplus;

namespace dfcamclp
{
	namespace
	{
		constexpr wchar_t ID_PREVIEW_BITMAP_PROP[] = L"DFCAMCLP_PREVIEW_BITMAP";
		constexpr UINT_PTR ID_PREVIEW_SUBCLASS_ADMIN = 0x9A01;
		constexpr UINT_PTR ID_PREVIEW_SUBCLASS_STUDENT = 0x9A02;

		void ID_Log(const wchar_t* format, ...)
		{
			wchar_t message[1800]{};
			va_list args; va_start(args, format);
			_vsnwprintf_s(message, _countof(message), _TRUNCATE, format, args);
			va_end(args);
			wchar_t modulePath[MAX_PATH]{};
			DWORD pathLength = GetModuleFileNameW(nullptr, modulePath, _countof(modulePath));
			if (!pathLength || pathLength >= _countof(modulePath))
			{
				OutputDebugStringW(L"Digital ID log: GetModuleFileNameW failed or truncated the path.\n");
				return;
			}
			wchar_t* slash = wcsrchr(modulePath, L'\\');
			if (!slash) slash = wcsrchr(modulePath, L'/');
			if (!slash) return;
			slash[1] = L'\0';
			if (wcscat_s(modulePath, L"DigitalID_Rendering_Log.txt") != 0) return;

			HANDLE file = CreateFileW(modulePath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
				nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (file == INVALID_HANDLE_VALUE)
			{
				wchar_t failure[256]{};
				swprintf_s(failure, L"Digital ID log: CreateFileW failed, error=%lu.\n", GetLastError());
				OutputDebugStringW(failure);
				return;
			}
			LARGE_INTEGER fileSize{};
			if (!GetFileSizeEx(file, &fileSize))
				OutputDebugStringW(L"Digital ID log: GetFileSizeEx failed.\n");
			else if (fileSize.QuadPart == 0)
			{
				const char bom[] = { static_cast<char>(0xEF), static_cast<char>(0xBB), static_cast<char>(0xBF) };
				DWORD written = 0;
				if (!WriteFile(file, bom, sizeof(bom), &written, nullptr) || written != sizeof(bom))
					OutputDebugStringW(L"Digital ID log: could not write UTF-8 BOM.\n");
			}
			wchar_t line[1900]{};
			swprintf_s(line, L"[%lu] %s\r\n", GetCurrentThreadId(), message);
			char utf8[6000]{};
			int byteCount = WideCharToMultiByte(CP_UTF8, 0, line, -1, utf8, static_cast<int>(_countof(utf8)), nullptr, nullptr);
			if (byteCount > 1)
			{
				DWORD written = 0;
				if (!WriteFile(file, utf8, static_cast<DWORD>(byteCount - 1), &written, nullptr) || written != static_cast<DWORD>(byteCount - 1))
					OutputDebugStringW(L"Digital ID log: WriteFile failed or wrote a short record.\n");
			}
			CloseHandle(file);
		}

		LRESULT CALLBACK ID_PictureProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
			UINT_PTR subclassId, DWORD_PTR refData)
		{
			UNREFERENCED_PARAMETER(refData);
			if (message == WM_PAINT)
			{
				SetLastError(ERROR_SUCCESS);
				HANDLE rawBitmap = GetPropW(hwnd, ID_PREVIEW_BITMAP_PROP);
				DWORD propError = GetLastError();
				BITMAP info{};
				SetLastError(ERROR_SUCCESS);
				int objectResult = rawBitmap ? GetObjectW(rawBitmap, sizeof(info), &info) : 0;
				DWORD objectError = GetLastError();
				ID_Log(L"ID_PictureProc WM_PAINT: HWND=%p subclass=%llu bitmap=%p GetObjectW=%d error=%lu dimensions=%ldx%ld; SelectObject=N/A, StretchBlt=N/A (native STATIC paints via DefSubclassProc); propError=%lu",
					hwnd, static_cast<unsigned long long>(subclassId), rawBitmap, objectResult, objectError,
					info.bmWidth, info.bmHeight, propError);
				LRESULT result = DefSubclassProc(hwnd, message, wParam, lParam);
				ID_Log(L"ID_PictureProc WM_PAINT complete: HWND=%p DefSubclassProc result=%lld", hwnd, static_cast<long long>(result));
				return result;
			}
			if (message == WM_NCDESTROY)
			{
				RemovePropW(hwnd, ID_PREVIEW_BITMAP_PROP);
				RemoveWindowSubclass(hwnd, ID_PictureProc, subclassId);
			}
			return DefSubclassProc(hwnd, message, wParam, lParam);
		}

		bool ID_SetPictureBitmap(HWND preview, HBITMAP bitmap)
		{
			BOOL isWindow = preview && IsWindow(preview);
			if (!isWindow)
			{
				ID_Log(L"ID_SetPictureBitmap: preview HWND=%p invalid, IsWindow=%d", preview, isWindow);
				return false;
			}
			wchar_t className[64]{}; GetClassNameW(preview, className, _countof(className));
			RECT client{}; GetClientRect(preview, &client);
			ID_Log(L"ID_SetPictureBitmap target details: HWND=%p controlId=%d class=%s style=0x%llX client=%ldx%ld",
				preview, GetDlgCtrlID(preview), className, static_cast<unsigned long long>(GetWindowLongPtrW(preview, GWL_STYLE)),
				client.right - client.left, client.bottom - client.top);
			SetLastError(ERROR_SUCCESS);
			BOOL propResult = bitmap ? SetPropW(preview, ID_PREVIEW_BITMAP_PROP, reinterpret_cast<HANDLE>(bitmap))
				: (RemovePropW(preview, ID_PREVIEW_BITMAP_PROP) != nullptr);
			DWORD propError = GetLastError();
			SetLastError(ERROR_SUCCESS);
			LRESULT sendResult = SendMessageW(preview, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(bitmap));
			DWORD sendError = GetLastError();
			HANDLE propValue = GetPropW(preview, ID_PREVIEW_BITMAP_PROP);
			HBITMAP staticReadback = reinterpret_cast<HBITMAP>(SendMessageW(preview, STM_GETIMAGE, IMAGE_BITMAP, 0));
			ID_Log(L"ID_SetPictureBitmap: HWND=%p IsWindow=%d bitmap=%p SetProp/RemoveProp=%d propValue=%p propError=%lu STM_SETIMAGE previous=%p STM_GETIMAGE=%p sendError=%lu",
				preview, isWindow, bitmap, propResult, propValue, propError, reinterpret_cast<void*>(sendResult), staticReadback, sendError);
			if (bitmap && !propResult) ID_Log(L"ERROR: SetPropW could not save preview bitmap property; error=%lu", propError);
			SetLastError(ERROR_SUCCESS);
			BOOL redrawResult = RedrawWindow(preview, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
			DWORD redrawError = GetLastError();
			ID_Log(L"ID_SetPictureBitmap: RedrawWindow=%d error=%lu", redrawResult, redrawError);
			if (!redrawResult) ID_Log(L"ERROR: RedrawWindow did not invalidate/update preview HWND=%p; error=%lu", preview, redrawError);
			// This HWND is created by ID_Picture with SS_BITMAP. Don't add readback
			// checks here: rejecting the valid control would detach and delete its image.
			return true;
		}
		bool ID_ReplacePreviewBitmap(HWND preview, HBITMAP& ownedBitmap, HBITMAP replacement, std::wstring* failure = nullptr)
		{
			// Detach the control's reference before deleting the previously-owned bitmap.
			ID_SetPictureBitmap(preview, nullptr);
			if (ownedBitmap) DeleteObject(ownedBitmap);
			ownedBitmap = replacement;
			if (!ownedBitmap) return true;
			if (!preview || !ID_SetPictureBitmap(preview, ownedBitmap))
			{
				if (failure) *failure = L"The preview control window is unavailable.";
				if (preview) ID_SetPictureBitmap(preview, nullptr);
				DeleteObject(ownedBitmap); ownedBitmap = nullptr;
				return false;
			}
			return true;
		}
		void ID_SetPage(HWND control, HWND page)
		{
			SetLastError(ERROR_SUCCESS);
			BOOL result = SetPropW(control, L"DFCAMCLP_PAGE", page);
			DWORD error = GetLastError();
			int controlId = control ? GetDlgCtrlID(control) : 0;
			if (controlId == IDC_ID_PREVIEW || controlId == IDC_MY_ID_PREVIEW)
				ID_Log(L"ID_SetPage: HWND=%p controlId=%d page=%p SetPropW=%d error=%lu",
					control, controlId, page, result, error);
			if (!result && (controlId == IDC_ID_PREVIEW || controlId == IDC_MY_ID_PREVIEW))
				ID_Log(L"ERROR: preview page property could not be attached.");
		}
		HWND ID_Label(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h, owner,
				reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			ID_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND ID_Button(HWND owner, HWND page, int id, const wchar_t* text, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, y, w, h, owner,
				reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			ID_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND ID_Edit(HWND owner, HWND page, int id, int x, int y, int w, int h, HFONT font)
		{
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
				x, y, w, h, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			ID_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND ID_Combo(HWND owner, HWND page, int id, int x, int y, int w, HFONT font)
		{
			HWND c = CreateWindowExW(0, WC_COMBOBOXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
				x, y, w, 220, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			ID_SetPage(c, page); SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE); return c;
		}
		HWND ID_Picture(HWND owner, HWND page, int id, int x, int y, int w, int h)
		{
			SetLastError(ERROR_SUCCESS);
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_BITMAP | SS_CENTERIMAGE,
				x, y, w, h, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			DWORD createError = GetLastError();
			UINT_PTR subclassId = id == IDC_ID_PREVIEW ? ID_PREVIEW_SUBCLASS_ADMIN : ID_PREVIEW_SUBCLASS_STUDENT;
			BOOL subclassResult = c ? SetWindowSubclass(c, ID_PictureProc, subclassId, 0) : FALSE;
			DWORD subclassError = GetLastError();
			ID_Log(L"ID_Picture: id=%d CreateWindowExW HWND=%p IsWindow=%d GetLastError=%lu SetWindowSubclass=%d error=%lu",
				id, c, c ? IsWindow(c) : FALSE, createError, subclassResult, subclassError);
			if (c) ID_SetPage(c, page);
			if (c && !subclassResult) ID_Log(L"ERROR: could not attach ID_PictureProc to preview control id=%d", id);
			return c;
		}
		std::wstring ID_ControlText(HWND owner, int id)
		{
			HWND c = GetDlgItem(owner, id); if (!c) return {};
			int n = GetWindowTextLengthW(c); std::wstring s(static_cast<size_t>(n) + 1, L'\0');
			GetWindowTextW(c, s.data(), n + 1); s.resize(n); return s;
		}
		std::wstring ID_Lower(std::wstring value)
		{
			std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
			return value;
		}
		std::wstring ID_ComboText(HWND owner, int id)
		{
			HWND c = GetDlgItem(owner, id); if (!c) return {};
			int i = static_cast<int>(SendMessageW(c, CB_GETCURSEL, 0, 0)); if (i < 0) return {};
			int n = static_cast<int>(SendMessageW(c, CB_GETLBTEXTLEN, i, 0));
			std::wstring s(static_cast<size_t>(n) + 1, L'\0'); SendMessageW(c, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(s.data())); s.resize(n);
			return s == L"All" ? L"" : s;
		}
		void ID_AddCombo(HWND combo, const std::vector<std::wstring>& values)
		{
			SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"All"));
			for (const auto& value : values) if (!value.empty()) SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value.c_str()));
			SendMessageW(combo, CB_SETCURSEL, 0, 0);
		}
		std::vector<std::wstring> ID_UniqueValues(const std::vector<StudentRecord>& students, int field)
		{
			std::vector<std::wstring> values;
			for (const auto& s : students)
			{
				const std::wstring& value = field == 0 ? s.program : field == 1 ? s.yearLevel : s.section;
				if (!value.empty() && std::find(values.begin(), values.end(), value) == values.end()) values.push_back(value);
			}
			std::sort(values.begin(), values.end()); return values;
		}
		std::wstring ID_NewToken()
		{
			GUID guid{}; if (FAILED(CoCreateGuid(&guid))) return {};
			wchar_t buffer[40]{}; if (!StringFromGUID2(guid, buffer, 40)) return {};
			std::wstring token(buffer);
			token.erase(std::remove_if(token.begin(), token.end(), [](wchar_t c) { return c == L'{' || c == L'}' || c == L'-'; }), token.end());
			return token;
		}
		CLSID ID_PngEncoder()
		{
			UINT count = 0, bytes = 0; CLSID result{};
			if (GetImageEncodersSize(&count, &bytes) != Ok || !bytes) return result;
			std::vector<BYTE> storage(bytes); auto encoders = reinterpret_cast<ImageCodecInfo*>(storage.data());
			if (GetImageEncoders(count, bytes, encoders) == Ok)
				for (UINT i = 0; i < count; ++i) if (wcscmp(encoders[i].MimeType, L"image/png") == 0) return encoders[i].Clsid;
			return result;
		}
		std::wstring ID_LatestAcademicYear(StudentDatabase& db, const std::wstring& studentId)
		{
			auto grades = db.GetGrades(studentId);
			for (const auto& grade : grades) if (!grade.academicYear.empty()) return grade.academicYear;
			return L"2026-2027";
		}
		std::wstring ID_ResolveLogoPath()
		{
			const wchar_t* rel = L"assets\\school_logo.jpg";
			if (GetFileAttributesW(rel) != INVALID_FILE_ATTRIBUTES) return rel;
			wchar_t exePath[MAX_PATH]{};
			if (GetModuleFileNameW(nullptr, exePath, MAX_PATH))
			{
				std::wstring dir(exePath);
				size_t slash = dir.find_last_of(L"\\/");
				if (slash != std::wstring::npos)
				{
					std::wstring candidate = dir.substr(0, slash + 1) + rel;
					if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) return candidate;
				}
			}
			return L"";
		}
		HBITMAP ID_BitmapToDIBSection(Bitmap& src, std::wstring* failure = nullptr)
		{
			int width = static_cast<int>(src.GetWidth());
			int height = static_cast<int>(src.GetHeight());
			Status sourceStatus = src.GetLastStatus();
			ID_Log(L"ID_BitmapToDIBSection source: valid=%d GetLastStatus=%d dimensions=%dx%d",
				sourceStatus == Ok && width > 0 && height > 0, static_cast<int>(sourceStatus), width, height);
			ID_Log(L"ID_BitmapToDIBSection: CreateDIBSection/CreateCompatibleDC/SelectObject/Graphics(memDC)/DrawImage are N/A; this implementation calls GDI+ Bitmap::GetHBITMAP directly.");
			if (src.GetLastStatus() != Ok)
			{
				if (failure) *failure = L"The rendered card bitmap is invalid.";
				return nullptr;
			}
			HBITMAP bitmap = nullptr;
			SetLastError(ERROR_SUCCESS);
			Status status = src.GetHBITMAP(Color(255, 255, 255, 255), &bitmap);
			DWORD conversionError = GetLastError();
			BITMAP bitmapInfo{};
			SetLastError(ERROR_SUCCESS);
			int objectResult = bitmap ? GetObjectW(bitmap, sizeof(bitmapInfo), &bitmapInfo) : 0;
			DWORD objectError = GetLastError();
			ID_Log(L"ID_BitmapToDIBSection: GetHBITMAP status=%d HBITMAP=%p GetLastError=%lu; GetObjectW=%d error=%lu dimensions=%ldx%ld",
				static_cast<int>(status), bitmap, conversionError, objectResult, objectError, bitmapInfo.bmWidth, bitmapInfo.bmHeight);
			if (status != Ok || !bitmap)
			{
				if (bitmap) DeleteObject(bitmap);
				if (failure) *failure = L"GDI+ could not convert the card to a Windows bitmap (status " + std::to_wstring(static_cast<int>(status)) + L").";
				ID_Log(L"ERROR: Bitmap::GetHBITMAP failed: status=%d GetLastError=%lu", static_cast<int>(status), conversionError);
				return nullptr;
			}
			ID_Log(L"ID_BitmapToDIBSection final HBITMAP validity=%d", objectResult == sizeof(bitmapInfo) && bitmapInfo.bmWidth > 0 && bitmapInfo.bmHeight > 0);
			return bitmap;
		}
		void ID_DrawText(Graphics& g, const wchar_t* text, REAL x, REAL y, REAL w, REAL h, REAL size, Color color, INT style = FontStyleRegular)
		{
			FontFamily family(L"Segoe UI"); Font font(&family, size, style, UnitPixel); SolidBrush brush(color);
			g.DrawString(text, -1, &font, RectF(x, y, w, h), nullptr, &brush);
		}
		std::unique_ptr<Bitmap> ID_RenderCard(const StudentRecord& student, const DigitalStudentIdRecord& id, const std::wstring& academicYear, int width, int height, std::wstring* failure = nullptr)
		{
			if (width <= 0 || height <= 0)
			{
				ID_Log(L"ID_RenderCard: invalid requested dimensions=%dx%d", width, height);
				if (failure) *failure = L"The preview control has an invalid size."; return nullptr;
			}
			auto bitmap = std::make_unique<Bitmap>(width, height, PixelFormat32bppARGB);
			Status bitmapStatus = bitmap->GetLastStatus();
			ID_Log(L"ID_RenderCard: Bitmap creation success=%d width=%d height=%d GetLastStatus=%d",
				bitmapStatus == Ok, width, height, static_cast<int>(bitmapStatus));
			if (bitmapStatus != Ok) { if (failure) *failure = L"GDI+ could not create the card bitmap."; return nullptr; }
			Graphics g(bitmap.get());
			Status graphicsStatus = g.GetLastStatus();
			ID_Log(L"ID_RenderCard: Graphics construction GetLastStatus=%d", static_cast<int>(graphicsStatus));
			if (graphicsStatus != Ok) { if (failure) *failure = L"GDI+ could not create the card drawing surface."; return nullptr; }
			g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
			g.Clear(Color(255, 255, 255, 255));
			SolidBrush navy(Color(255, 13, 27, 56)), blue(Color(255, 37, 99, 235)), light(Color(255, 241, 245, 249));
			const REAL sx = width / 1200.0f, sy = height / 760.0f;
			g.FillRectangle(&navy, 0.0f, 0.0f, static_cast<REAL>(width), 138.0f * sy);
			g.FillRectangle(&blue, 0.0f, 138.0f * sy, static_cast<REAL>(width), 6.0f * sy);

			// Draw DFCAMCLP school logo if present
			std::wstring logoPath = ID_ResolveLogoPath();
			REAL textStartX = 44.0f * sx;
			if (!logoPath.empty())
			{
				Image logo(logoPath.c_str());
				if (logo.GetLastStatus() == Ok)
				{
					RectF logoRect(38.0f * sx, 22.0f * sy, 94.0f * sx, 94.0f * sy);
					SolidBrush whiteBg(Color(255, 255, 255, 255));
					g.FillEllipse(&whiteBg, logoRect);
					g.DrawImage(&logo, RectF(logoRect.X + 4.0f * sx, logoRect.Y + 4.0f * sy, logoRect.Width - 8.0f * sx, logoRect.Height - 8.0f * sy));
					Pen logoRing(Color(255, 56, 189, 248), 2.5f * sx);
					g.DrawEllipse(&logoRing, logoRect);
					textStartX = 152.0f * sx;
				}
			}

			ID_DrawText(g, L"DR. FILEMON C. AGUILAR MEMORIAL COLLEGE OF LAS PI\x00D1AS", textStartX, 28*sy, 980*sx, 36*sy, 24*sx, Color(255,255,255,255), FontStyleBold);
			ID_DrawText(g, L"DFCAMCLP  \x2022  OFFICIAL DIGITAL STUDENT IDENTIFICATION", textStartX, 72*sy, 860*sx, 28*sy, 17*sx, Color(255,147,197,253), FontStyleBold);

			// Keep the student identity visible even when no profile photo was uploaded.
			std::wstring dispName = student.fullName;
			if (dispName.empty()) dispName = student.firstName + L" " + student.lastName;
			std::wstring initials;
			for (size_t i = 0; i < dispName.size(); ++i)
			{
				if (!iswspace(dispName[i]) && (i == 0 || iswspace(dispName[i - 1])))
					initials.push_back(static_cast<wchar_t>(towupper(dispName[i])));
			}
			if (initials.size() > 2) initials.resize(2);
			if (initials.empty()) initials = L"ST";

			// Student profile photo
			RectF photo(46*sx, 182*sy, 232*sx, 280*sy);
			if (!student.profilePicturePath.empty())
			{
				Image image(student.profilePicturePath.c_str());
				if (image.GetLastStatus() == Ok)
				{
					REAL scale = (std::min)(photo.Width / image.GetWidth(), photo.Height / image.GetHeight());
					REAL dw = image.GetWidth()*scale, dh = image.GetHeight()*scale;
					g.FillRectangle(&light, photo);
					g.DrawImage(&image, RectF(photo.X+(photo.Width-dw)/2, photo.Y+(photo.Height-dh)/2, dw, dh));
				}
				else
				{
					g.FillRectangle(&light, photo);
					SolidBrush avatarBlue(Color(255, 96, 165, 250));
					REAL d = (std::min)(photo.Width, photo.Height) * 0.76f;
					RectF avatar(photo.X + (photo.Width-d)/2, photo.Y + (photo.Height-d)/2, d, d);
					g.FillEllipse(&avatarBlue, avatar);
					FontFamily family(L"Segoe UI"); Font avatarFont(&family, d*0.34f, FontStyleBold, UnitPixel);
					SolidBrush avatarText(Color(255, 13, 27, 56)); StringFormat centered;
					centered.SetAlignment(StringAlignmentCenter); centered.SetLineAlignment(StringAlignmentCenter);
					g.DrawString(initials.c_str(), -1, &avatarFont, avatar, &centered, &avatarText);
				}
			}
			else
			{
				g.FillRectangle(&light, photo);
				SolidBrush avatarBlue(Color(255, 96, 165, 250));
				REAL d = (std::min)(photo.Width, photo.Height) * 0.76f;
				RectF avatar(photo.X + (photo.Width-d)/2, photo.Y + (photo.Height-d)/2, d, d);
				g.FillEllipse(&avatarBlue, avatar);
				FontFamily family(L"Segoe UI"); Font avatarFont(&family, d*0.34f, FontStyleBold, UnitPixel);
				SolidBrush avatarText(Color(255, 13, 27, 56)); StringFormat centered;
				centered.SetAlignment(StringAlignmentCenter); centered.SetLineAlignment(StringAlignmentCenter);
				g.DrawString(initials.c_str(), -1, &avatarFont, avatar, &centered, &avatarText);
			}
			Pen photoBorder(Color(255,37,99,235), 2.5f*sx); g.DrawRectangle(&photoBorder, photo.X, photo.Y, photo.Width, photo.Height);

			// Student Details
			ID_DrawText(g, dispName.c_str(), 312*sx, 184*sy, 480*sx, 54*sy, 30*sx, Color(255,13,27,56), FontStyleBold);
			ID_DrawText(g, L"STUDENT ID", 314*sx, 258*sy, 250*sx, 24*sy, 14*sx, Color(255,100,116,139), FontStyleBold);
			ID_DrawText(g, student.studentId.c_str(), 314*sx, 282*sy, 440*sx, 38*sy, 25*sx, Color(255,37,99,235), FontStyleBold);
			ID_DrawText(g, L"COURSE / PROGRAM", 314*sx, 342*sy, 250*sx, 22*sy, 14*sx, Color(255,100,116,139), FontStyleBold);
			ID_DrawText(g, student.program.c_str(), 314*sx, 366*sy, 460*sx, 30*sy, 21*sx, Color(255,30,41,59), FontStyleBold);
			std::wstring yearSection = student.yearLevel + L"  |  Section " + student.section;
			ID_DrawText(g, L"YEAR LEVEL / SECTION", 314*sx, 420*sy, 320*sx, 22*sy, 14*sx, Color(255,100,116,139), FontStyleBold);
			ID_DrawText(g, yearSection.c_str(), 314*sx, 444*sy, 460*sx, 30*sy, 20*sx, Color(255,30,41,59));
			ID_DrawText(g, L"ACADEMIC YEAR", 314*sx, 498*sy, 240*sx, 22*sy, 14*sx, Color(255,100,116,139), FontStyleBold);
			ID_DrawText(g, academicYear.c_str(), 314*sx, 522*sy, 350*sx, 30*sy, 20*sx, Color(255,30,41,59));

			const wchar_t* status = id.status.c_str();
			ID_DrawText(g, L"ID STATUS", 46*sx, 492*sy, 180*sx, 22*sy, 14*sx, Color(255,100,116,139), FontStyleBold);
			ID_DrawText(g, status, 46*sx, 518*sy, 220*sx, 34*sy, 22*sx, id.status == L"Active" ? Color(255,22,163,74) : Color(255,220,38,38), FontStyleBold);

			// Separate Right-Side QR Verification Panel
			RectF qrPanel(808*sx, 174*sy, 354*sx, 456*sy);
			SolidBrush qrPanelBg(Color(255, 248, 250, 252));
			Pen qrPanelBorder(Color(255, 191, 219, 254), 2.0f*sx);
			g.FillRectangle(&qrPanelBg, qrPanel);
			g.DrawRectangle(&qrPanelBorder, qrPanel);
			g.FillRectangle(&navy, qrPanel.X, qrPanel.Y, qrPanel.Width, 44.0f*sy);
			ID_DrawText(g, L"QR VERIFICATION", qrPanel.X + 78*sx, qrPanel.Y + 10*sy, 220*sx, 28*sy, 17*sx, Color(255,255,255,255), FontStyleBold);

			if (id.status == L"Active" && !id.token.empty())
			{
				// High contrast QR with a four-module quiet zone around it.
				std::string payload = "DFCAMCLP-ID:v1:";
				for (wchar_t c : id.token) payload.push_back(static_cast<char>(c));
				auto qr = qrcodegen::QrCode::encodeText(payload.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
				int modules = qr.getSize() + 8; REAL box = 290*sx, module = box / modules, ox = qrPanel.X + 32*sx, oy = qrPanel.Y + 62*sy;
				SolidBrush white(Color(255,255,255,255)), black(Color(255,0,0,0));
				g.FillRectangle(&white, ox, oy, box, box);
				for (int y = 0; y < qr.getSize(); ++y) for (int x = 0; x < qr.getSize(); ++x)
					if (qr.getModule(x, y)) g.FillRectangle(&black, ox+(x+4)*module, oy+(y+4)*module, module+0.25f, module+0.25f);
				ID_DrawText(g, L"Scan to verify student ID", qrPanel.X + 52*sx, qrPanel.Y + 368*sy, 260*sx, 28*sy, 17*sx, Color(255,13,27,56), FontStyleBold);
				std::wstring refText = L"REF: " + id.token.substr(0, (std::min<size_t>)(12, id.token.size()));
				ID_DrawText(g, refText.c_str(), qrPanel.X + 68*sx, qrPanel.Y + 402*sy, 240*sx, 24*sy, 14*sx, Color(255,100,116,139), FontStyleBold);
			}
			else
			{
				ID_DrawText(g, L"ID NOT ISSUED", qrPanel.X + 68*sx, qrPanel.Y + 150*sy, 240*sx, 36*sy, 24*sx, Color(255,100,116,139), FontStyleBold);
				ID_DrawText(g, L"Click Generate / Regenerate", qrPanel.X + 42*sx, qrPanel.Y + 205*sy, 280*sx, 28*sy, 16*sx, Color(255,30,41,59));
				ID_DrawText(g, L"to create a verified QR code.", qrPanel.X + 42*sx, qrPanel.Y + 235*sy, 280*sx, 28*sy, 16*sx, Color(255,30,41,59));
			}
			Pen footerRule(Color(255,37,99,235), 2.0f*sx); g.DrawLine(&footerRule, 44*sx, 670*sy, 1156*sx, 670*sy);
			ID_DrawText(g, L"DFCAMCLP Student Record Management System  |  Official Digital ID", 46*sx, 690*sy, 800*sx, 30*sy, 16*sx, Color(255,100,116,139));
			g.Flush(FlushIntentionSync);
			Status finalGraphicsStatus = g.GetLastStatus();
			Status finalBitmapStatus = bitmap->GetLastStatus();
			ID_Log(L"ID_RenderCard final status: Graphics=%d Bitmap=%d dimensions=%dx%d",
				static_cast<int>(finalGraphicsStatus), static_cast<int>(finalBitmapStatus), width, height);
			if (finalGraphicsStatus != Ok || finalBitmapStatus != Ok)
			{
				if (failure) *failure = L"GDI+ reported an error while drawing the card.";
				return nullptr;
			}
			return bitmap;
		}
		HBITMAP ID_CreatePreviewBitmap(const StudentRecord& student, const DigitalStudentIdRecord& id, const std::wstring& academicYear, int width, int height, std::wstring* failure = nullptr)
		{
			ID_Log(L"ID_CreatePreviewBitmap begin: studentId=%s dimensions=%dx%d", student.studentId.c_str(), width, height);
			auto card = ID_RenderCard(student, id, academicYear, width, height, failure);
			HBITMAP result = card ? ID_BitmapToDIBSection(*card, failure) : nullptr;
			ID_Log(L"ID_CreatePreviewBitmap complete: HBITMAP=%p success=%d", result, result != nullptr);
			return result;
		}
		bool ID_SaveBitmap(Bitmap& bitmap, const std::wstring& path)
		{
			CLSID png = ID_PngEncoder();
			if (png.Data1 == 0 && png.Data2 == 0 && png.Data3 == 0) return false;
			return bitmap.Save(path.c_str(), &png, nullptr) == Ok;
		}
	}

	void Application::BuildAdminDigitalIdPage(HWND parent)
	{
		ID_Label(window_, parent, 8010, L"Digital Student ID Management", 255, 28, 700, 38, titleFont_);
		ID_Label(window_, parent, 8011, L"Search by ID or name", 260, 76, 240, 22, regularFont_);
		ID_Edit(window_, parent, IDC_ID_SEARCH, 260, 99, 430, 32, regularFont_);
		ID_Label(window_, parent, 8012, L"Course", 260, 137, 120, 20, regularFont_); ID_Combo(window_, parent, IDC_ID_COURSE_FILTER, 260, 158, 130, regularFont_);
		ID_Label(window_, parent, 8013, L"Year", 400, 137, 120, 20, regularFont_); ID_Combo(window_, parent, IDC_ID_YEAR_FILTER, 400, 158, 120, regularFont_);
		ID_Label(window_, parent, 8014, L"Section", 530, 137, 150, 20, regularFont_); ID_Combo(window_, parent, IDC_ID_SECTION_FILTER, 530, 158, 160, regularFont_);
		ID_Label(window_, parent, 8015, L"Registered students", 260, 192, 300, 24, headerFont_);
		digitalIdTable_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
			260, 220, 430, 375, window_, reinterpret_cast<HMENU>(IDC_ID_TABLE), instance_, nullptr);
		ID_SetPage(digitalIdTable_, parent); ListView_SetExtendedListViewStyle(digitalIdTable_, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
		const wchar_t* headers[] = { L"Student ID", L"Name", L"Course", L"Year", L"Section", L"ID Status" };
		const int widths[] = { 80, 105, 70, 55, 55, 65 };
		for (int i = 0; i < 6; ++i) { LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH; col.pszText = const_cast<LPWSTR>(headers[i]); col.cx = widths[i]; ListView_InsertColumn(digitalIdTable_, i, &col); }
		ID_Label(window_, parent, 8016, L"ID preview", 710, 78, 300, 24, headerFont_);
		digitalIdPreviewControl_ = ID_Picture(window_, parent, IDC_ID_PREVIEW, 710, 108, 470, 297);
		HWND preview = digitalIdPreviewControl_;
		digitalIdStatusLabel_ = ID_Label(window_, parent, IDC_ID_STATUS_LABEL, L"Select a student to preview or manage their ID.", 710, 412, 465, 30, regularFont_);
		if (!preview) SetWindowTextW(digitalIdStatusLabel_, L"Preview control could not be created.");
		ID_Button(window_, parent, IDC_ID_GENERATE, L"Generate / Regenerate", 710, 448, 225, 36, mediumFont_);
		ID_Button(window_, parent, IDC_ID_STATUS_TOGGLE, L"Activate / Deactivate", 945, 448, 225, 36, regularFont_);
		ID_Button(window_, parent, IDC_ID_SAVE, L"Save PNG", 710, 492, 140, 34, regularFont_);
		ID_Button(window_, parent, IDC_ID_OPEN, L"Open saved ID", 860, 492, 160, 34, regularFont_);
		ID_Label(window_, parent, 8017, L"Verify scanned token", 710, 536, 220, 20, regularFont_);
		ID_Edit(window_, parent, IDC_ID_VERIFY_INPUT, 710, 558, 325, 32, regularFont_);
		ID_Button(window_, parent, IDC_ID_VERIFY_BUTTON, L"Verify", 1045, 558, 125, 32, regularFont_);
	}

	void Application::BuildStudentDigitalIdPage(HWND parent)
	{
		ID_Label(window_, parent, 8020, L"My Digital Student ID", 255, 28, 700, 38, titleFont_);
		ID_Label(window_, parent, 8021, L"Your ID is linked to your authenticated student account.", 260, 72, 700, 26, regularFont_);
		myDigitalIdPreviewControl_ = ID_Picture(window_, parent, IDC_MY_ID_PREVIEW, 350, 105, 800, 500);
		HWND preview = myDigitalIdPreviewControl_;
		myDigitalIdStatusLabel_ = ID_Label(window_, parent, IDC_MY_ID_STATUS, L"", 350, 610, 800, 28, regularFont_);
		if (!preview) SetWindowTextW(myDigitalIdStatusLabel_, L"Preview control could not be created.");
		ID_Button(window_, parent, IDC_MY_ID_SAVE, L"Save My ID as PNG", 350, 642, 210, 38, mediumFont_);
		ID_Button(window_, parent, IDC_MY_ID_PRINT, L"Print My ID", 575, 642, 165, 38, regularFont_);
	}

	void Application::ShowAdminDigitalIdPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{ MessageBoxW(window_, L"Access denied. Administrator privileges are required for Digital Student ID Management.", L"Access Control", MB_ICONWARNING); return; }
		ShowPage(pageDigitalId_); digitalIdSelectedStudentId_.clear(); digitalIdLastImagePath_.clear();
		ID_ReplacePreviewBitmap(digitalIdPreviewControl_, digitalIdPreviewBitmap_, nullptr);
		ListView_DeleteAllItems(digitalIdTable_);
		for (int id : { IDC_ID_COURSE_FILTER, IDC_ID_YEAR_FILTER, IDC_ID_SECTION_FILTER }) SendMessageW(GetDlgItem(window_, id), CB_RESETCONTENT, 0, 0);
		SetWindowTextW(GetDlgItem(window_, IDC_ID_SEARCH), L"");
		auto students = db_.LoadAll();
		for (const auto& legacy : store_.Students())
			if (std::none_of(students.begin(), students.end(), [&](const StudentRecord& saved) { return saved.studentId == legacy.studentId; }))
			{
				std::wstring syncError;
				if (db_.InsertOrReplace(legacy, syncError)) students.push_back(legacy);
			}
		ID_AddCombo(GetDlgItem(window_, IDC_ID_COURSE_FILTER), ID_UniqueValues(students, 0));
		ID_AddCombo(GetDlgItem(window_, IDC_ID_YEAR_FILTER), ID_UniqueValues(students, 1));
		ID_AddCombo(GetDlgItem(window_, IDC_ID_SECTION_FILTER), ID_UniqueValues(students, 2));
		RefreshDigitalIdTable();
	}

	void Application::ShowStudentDigitalIdPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Student) { ShowLoginPage(); return; }
		ShowPage(pageMyDigitalId_);
		// Recheck role and linked ID here; the page never accepts a caller-supplied student ID.
		const std::wstring ownId = currentAccount_.linkedStudentId;
		DigitalStudentIdRecord id; const StudentRecord* student = ownId.empty() ? nullptr : db_.FindById(ownId);
		if (!student || !db_.GetDigitalStudentId(ownId, id) || id.status != L"Active")
		{
			digitalIdLastImagePath_.clear();
			ID_ReplacePreviewBitmap(myDigitalIdPreviewControl_, myDigitalIdPreviewBitmap_, nullptr);
			SetWindowTextW(myDigitalIdStatusLabel_, L"No active digital student ID is available. Please contact the school administrator.");
			return;
		}
		DigitalStudentIdRecord verified;
		if (!db_.ValidateDigitalStudentIdToken(id.token, verified) || verified.status != L"Active" || verified.studentId != ownId)
		{
			digitalIdLastImagePath_.clear();
			ID_ReplacePreviewBitmap(myDigitalIdPreviewControl_, myDigitalIdPreviewBitmap_, nullptr);
			SetWindowTextW(myDigitalIdStatusLabel_, L"The QR reference could not be verified."); return;
		}
		RECT previewRect{}; GetClientRect(myDigitalIdPreviewControl_, &previewRect);
		int pw = previewRect.right > 10 ? static_cast<int>(previewRect.right) : 800;
		int ph = previewRect.bottom > 10 ? static_cast<int>(previewRect.bottom) : 500;
		HWND preview = myDigitalIdPreviewControl_;
		std::wstring previewError;
		HBITMAP rendered = ID_CreatePreviewBitmap(*student, id, ID_LatestAcademicYear(db_, ownId), pw, ph, &previewError);
		ID_ReplacePreviewBitmap(preview, myDigitalIdPreviewBitmap_, rendered, &previewError);
		if (myDigitalIdPreviewBitmap_)
		{
			SetWindowTextW(myDigitalIdStatusLabel_, L"Active ID loaded from the existing student record.");
		}
		else SetWindowTextW(myDigitalIdStatusLabel_, previewError.empty() ? L"The Active ID is valid, but its preview could not be displayed." : previewError.c_str());
	}

	void Application::RefreshDigitalIdTable()
	{
		if (!digitalIdTable_ || !hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		ListView_DeleteAllItems(digitalIdTable_); auto students = db_.LoadAll();
		for (const auto& legacy : store_.Students())
			if (std::none_of(students.begin(), students.end(), [&](const StudentRecord& saved) { return saved.studentId == legacy.studentId; }))
			{
				std::wstring syncError;
				if (db_.InsertOrReplace(legacy, syncError)) students.push_back(legacy);
			}
		std::wstring search = ID_ControlText(window_, IDC_ID_SEARCH);
		while (!search.empty() && iswspace(search.front())) search.erase(search.begin());
		while (!search.empty() && iswspace(search.back())) search.pop_back();
		search = ID_Lower(search);
		std::wstring course = ID_ComboText(window_, IDC_ID_COURSE_FILTER), year = ID_ComboText(window_, IDC_ID_YEAR_FILTER), section = ID_ComboText(window_, IDC_ID_SECTION_FILTER);
		int row = 0;
		for (const auto& s : students)
		{
			std::wstring displayName = s.fullName;
			if (displayName.empty())
			{
				displayName = s.firstName;
				if (!s.middleName.empty()) displayName += (displayName.empty() ? L"" : L" ") + s.middleName;
				if (!s.lastName.empty()) displayName += (displayName.empty() ? L"" : L" ") + s.lastName;
			}
			std::wstring searchable = ID_Lower(s.studentId + L" " + displayName + L" " + s.firstName + L" " + s.lastName);
			if (!search.empty() && searchable.find(search) == std::wstring::npos) continue;
			if ((!course.empty() && s.program != course) || (!year.empty() && s.yearLevel != year) || (!section.empty() && s.section != section)) continue;
			DigitalStudentIdRecord id; std::wstring status = db_.GetDigitalStudentId(s.studentId, id) ? id.status : L"Not issued";
			LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = row; item.pszText = const_cast<LPWSTR>(s.studentId.c_str()); ListView_InsertItem(digitalIdTable_, &item);
			std::wstring fields[] = { displayName, s.program, s.yearLevel, s.section, status };
			for (int c = 0; c < 5; ++c) ListView_SetItemText(digitalIdTable_, row, c + 1, fields[c].data()); ++row;
		}
		const int visibleRowCount = ListView_GetItemCount(digitalIdTable_);
		if (visibleRowCount > 0)
		{
			int selectedRow = -1;
			if (!digitalIdSelectedStudentId_.empty())
			{
				for (int i = 0; i < visibleRowCount; ++i)
				{
					wchar_t visibleId[256]{};
					ListView_GetItemText(digitalIdTable_, i, 0, visibleId, 256);
					if (digitalIdSelectedStudentId_ == visibleId) { selectedRow = i; break; }
				}
			}
			if (selectedRow < 0) selectedRow = 0;
			wchar_t idText[256]{};
			ListView_GetItemText(digitalIdTable_, selectedRow, 0, idText, 256);
			digitalIdSelectedStudentId_ = idText;
			ListView_SetItemState(digitalIdTable_, selectedRow, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
			PreviewSelectedDigitalId();
		}
		else
		{
			digitalIdSelectedStudentId_.clear();
			ID_ReplacePreviewBitmap(digitalIdPreviewControl_, digitalIdPreviewBitmap_, nullptr);
			SetWindowTextW(digitalIdStatusLabel_, students.empty() ? L"No student records are available." : L"No students match the current search or filters.");
		}
	}

	void Application::PreviewSelectedDigitalId()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		if (digitalIdSelectedStudentId_.empty())
		{
			int row = ListView_GetNextItem(digitalIdTable_, -1, LVNI_SELECTED); if (row < 0) return;
			wchar_t idText[256]{}; ListView_GetItemText(digitalIdTable_, row, 0, idText, 256); digitalIdSelectedStudentId_ = idText;
		}
		const StudentRecord* student = db_.FindById(digitalIdSelectedStudentId_); DigitalStudentIdRecord id;
		if (!student)
		{
			digitalIdSelectedStudentId_.clear();
			ID_ReplacePreviewBitmap(digitalIdPreviewControl_, digitalIdPreviewBitmap_, nullptr);
			SetWindowTextW(digitalIdStatusLabel_, L"The selected student record could not be loaded.");
			return;
		}
		bool hasSavedId = db_.GetDigitalStudentId(student->studentId, id);
		if (!hasSavedId) id.status = L"Not issued";
		if (!hasSavedId || id.status != L"Active" || id.token.empty())
		{
			if (!hasSavedId) SetWindowTextW(digitalIdStatusLabel_, L"No ID issued yet. This is a profile preview; generate an ID to create its QR code.");
			else if (id.status == L"Active" && id.token.empty()) SetWindowTextW(digitalIdStatusLabel_, L"This Active ID has no readable QR token. Use Generate / Regenerate to repair it.");
			else SetWindowTextW(digitalIdStatusLabel_, (L"ID status: " + id.status + L". Generate / Regenerate an Active ID to display a QR code.").c_str());
			if (id.status == L"Active" && id.token.empty()) id.status = L"Token missing";
			RECT previewRect{}; GetClientRect(digitalIdPreviewControl_, &previewRect);
			int pw = previewRect.right > 10 ? static_cast<int>(previewRect.right) : 470;
			int ph = previewRect.bottom > 10 ? static_cast<int>(previewRect.bottom) : 297;
			HWND preview = digitalIdPreviewControl_;
			std::wstring previewError;
			HBITMAP rendered = ID_CreatePreviewBitmap(*student, id, ID_LatestAcademicYear(db_, student->studentId), pw, ph, &previewError);
			ID_ReplacePreviewBitmap(preview, digitalIdPreviewBitmap_, rendered, &previewError);
			if (!digitalIdPreviewBitmap_) SetWindowTextW(digitalIdStatusLabel_, previewError.empty() ? L"The student profile preview could not be displayed." : previewError.c_str());
			return;
		}
		DigitalStudentIdRecord verified;
		if (!db_.ValidateDigitalStudentIdToken(id.token, verified) || verified.status != L"Active" || verified.studentId != student->studentId)
		{
			ID_ReplacePreviewBitmap(digitalIdPreviewControl_, digitalIdPreviewBitmap_, nullptr);
			SetWindowTextW(digitalIdStatusLabel_, L"The saved QR reference is invalid or belongs to another student."); return;
		}
		RECT previewRect{}; GetClientRect(digitalIdPreviewControl_, &previewRect);
		int pw = previewRect.right > 10 ? static_cast<int>(previewRect.right) : 470;
		int ph = previewRect.bottom > 10 ? static_cast<int>(previewRect.bottom) : 297;
		HWND preview = digitalIdPreviewControl_;
		std::wstring previewError;
		HBITMAP rendered = ID_CreatePreviewBitmap(*student, id, ID_LatestAcademicYear(db_, student->studentId), pw, ph, &previewError);
		ID_ReplacePreviewBitmap(preview, digitalIdPreviewBitmap_, rendered, &previewError);
		if (!digitalIdPreviewBitmap_)
		{
			SetWindowTextW(digitalIdStatusLabel_, previewError.empty() ? L"The ID is Active, but its preview could not be displayed." : previewError.c_str());
			return;
		}
		SetWindowTextW(digitalIdStatusLabel_, L"ID status: Active  |  QR preview ready.");
	}

	void Application::GenerateSelectedDigitalId()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		if (digitalIdSelectedStudentId_.empty()) { PreviewSelectedDigitalId(); if (digitalIdSelectedStudentId_.empty()) { MessageBoxW(window_, L"Select a student first.", L"Digital Student ID", MB_ICONINFORMATION); return; } }
		std::wstring error, token = ID_NewToken();
		if (token.empty() || !db_.IssueDigitalStudentId(digitalIdSelectedStudentId_, token, error))
		{ std::wstring message = error.empty() ? L"Could not create a unique QR identifier." : error; MessageBoxW(window_, message.c_str(), L"Digital Student ID", MB_ICONERROR); return; }
		RecordActivity(currentAccount_, L"Digital Student ID generated", L"Digital Student ID", L"Student ID: " + digitalIdSelectedStudentId_);
		digitalIdLastImagePath_.clear(); RefreshDigitalIdTable(); PreviewSelectedDigitalId();
	}

	void Application::SaveCurrentDigitalId(bool studentView)
	{
		std::wstring studentId;
		if (studentView)
		{
			if (!hasCurrentAccount_ || currentAccount_.role != Role::Student) return;
			studentId = currentAccount_.linkedStudentId;
		}
		else
		{
			if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
			studentId = digitalIdSelectedStudentId_;
		}
		DigitalStudentIdRecord id;
		if (studentId.empty() || !db_.GetDigitalStudentId(studentId, id) || id.status != L"Active")
		{ MessageBoxW(window_, L"An active digital ID is required before saving.", L"Save Digital ID", MB_ICONWARNING); return; }
		DigitalStudentIdRecord verified;
		if (!db_.ValidateDigitalStudentIdToken(id.token, verified) || verified.status != L"Active" || verified.studentId != studentId)
		{ MessageBoxW(window_, L"The QR token is invalid or inactive.", L"Save Digital ID", MB_ICONWARNING); return; }
		const StudentRecord* student = db_.FindById(studentId); if (!student) return;
		wchar_t path[MAX_PATH]{}; OPENFILENAMEW ofn{}; ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = window_; ofn.lpstrFilter = L"PNG image (*.png)\0*.png\0\0";
		ofn.lpstrFile = path; ofn.nMaxFile = MAX_PATH; ofn.lpstrDefExt = L"png";
		if (!GetSaveFileNameW(&ofn)) return;
		auto image = ID_RenderCard(*student, id, ID_LatestAcademicYear(db_, studentId), 1200, 760);
		if (!image || !ID_SaveBitmap(*image, path)) { MessageBoxW(window_, L"The PNG ID image could not be rendered or saved.", L"Save Digital ID", MB_ICONERROR); return; }
		digitalIdLastImagePath_ = path;
		MessageBoxW(window_, L"Digital student ID saved as a PNG image.", L"Save Digital ID", MB_ICONINFORMATION);
	}

	void Application::OpenDigitalIdImage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		digitalIdLastImagePath_.clear();
		if (digitalIdLastImagePath_.empty() || GetFileAttributesW(digitalIdLastImagePath_.c_str()) == INVALID_FILE_ATTRIBUTES)
			SaveCurrentDigitalId(false);
		if (!digitalIdLastImagePath_.empty()) ShellExecuteW(window_, L"open", digitalIdLastImagePath_.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
	}

	void Application::PrintMyDigitalId()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Student) return;
		digitalIdLastImagePath_.clear();
		if (digitalIdLastImagePath_.empty() || GetFileAttributesW(digitalIdLastImagePath_.c_str()) == INVALID_FILE_ATTRIBUTES)
			SaveCurrentDigitalId(true);
		if (!digitalIdLastImagePath_.empty()) ShellExecuteW(window_, L"print", digitalIdLastImagePath_.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
	}

	void Application::ValidateDigitalIdInput()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin) return;
		std::wstring input = ID_ControlText(window_, IDC_ID_VERIFY_INPUT); constexpr const wchar_t prefix[] = L"DFCAMCLP-ID:v1:";
		if (input.rfind(prefix, 0) == 0) input.erase(0, _countof(prefix) - 1);
		DigitalStudentIdRecord id;
		if (!db_.ValidateDigitalStudentIdToken(input, id)) { MessageBoxW(window_, L"Invalid or unknown QR token.", L"QR Verification", MB_ICONWARNING); return; }
		if (id.status != L"Active") { MessageBoxW(window_, (L"This ID is " + id.status + L" and is not valid.").c_str(), L"QR Verification", MB_ICONWARNING); return; }
		const StudentRecord* student = db_.FindById(id.studentId);
		if (!student) { MessageBoxW(window_, L"This QR token is not linked to a registered student.", L"QR Verification", MB_ICONWARNING); return; }
		auto grades = db_.GetGrades(id.studentId);
		double totalUnits = 0.0;
		double gwa = db_.ComputeGWA(grades, totalUnits);
		std::wstring details = L"Verified active ID\nStudent: " + student->fullName + L"\nStudent ID: " + student->studentId;
		wchar_t summary[128]{};
		if (grades.empty()) details += L"\n\nNo subject grades are recorded.";
		else
		{
			swprintf_s(summary, L"\n\nGWA: %.2f    Total units: %.1f", gwa, totalUnits);
			details += summary;
			details += L"\n\nSubject grades:";
			for (const auto& grade : grades)
			{
				wchar_t gradeText[32]{};
				swprintf_s(gradeText, L"%.2f", grade.grade);
				details += L"\n" + grade.subjectCode + L" - " + grade.subjectName + L": " + gradeText;
				if (!grade.semester.empty() || !grade.academicYear.empty()) details += L" (" + grade.semester + L" " + grade.academicYear + L")";
			}
		}
		MessageBoxW(window_, details.c_str(), L"Verified ID - Academic Grades", MB_ICONINFORMATION);
	}
}
