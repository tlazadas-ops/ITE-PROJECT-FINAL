// DFCAMCLP - Phase 9: Digital student IDs and QR references
#include "Phase1App.h"
#include "qrcodegen.hpp"

#include <commctrl.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <algorithm>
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
		constexpr wchar_t ID_PICTURE_CLASS[] = L"DFCAMCLP_DIGITAL_ID_PREVIEW";
		constexpr UINT ID_PICTURE_SET_BITMAP = WM_APP + 0x2A1;
		LRESULT CALLBACK ID_PictureProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
		{
			if (message == ID_PICTURE_SET_BITMAP)
			{
				HANDLE previous = GetPropW(hwnd, L"DFCAMCLP_PREVIEW_BITMAP");
				if (lParam) SetPropW(hwnd, L"DFCAMCLP_PREVIEW_BITMAP", reinterpret_cast<HANDLE>(lParam));
				else RemovePropW(hwnd, L"DFCAMCLP_PREVIEW_BITMAP");
				InvalidateRect(hwnd, nullptr, TRUE);
				return reinterpret_cast<LRESULT>(previous);
			}
			if (message == WM_ERASEBKGND) return 1;
			if (message == WM_PAINT)
			{
				PAINTSTRUCT paint{};
				HDC dc = BeginPaint(hwnd, &paint);
				RECT client{}; GetClientRect(hwnd, &client);
				HBRUSH background = CreateSolidBrush(RGB(245, 247, 251));
				FillRect(dc, &client, background); DeleteObject(background);
				HBITMAP bitmap = reinterpret_cast<HBITMAP>(GetPropW(hwnd, L"DFCAMCLP_PREVIEW_BITMAP"));
				BITMAP info{};
				if (bitmap && GetObjectW(bitmap, sizeof(info), &info) == sizeof(info) && info.bmWidth > 0 && info.bmHeight > 0)
				{
					HDC memDc = CreateCompatibleDC(dc);
					if (memDc)
					{
						HGDIOBJ oldBmp = SelectObject(memDc, bitmap);
						SetStretchBltMode(dc, HALFTONE);
						SetBrushOrgEx(dc, 0, 0, nullptr);
						StretchBlt(dc, 0, 0, client.right, client.bottom, memDc, 0, 0, info.bmWidth, info.bmHeight, SRCCOPY);
						SelectObject(memDc, oldBmp);
						DeleteDC(memDc);
					}
				}
				else
				{
					SetBkMode(dc, TRANSPARENT);
					SetTextColor(dc, RGB(100, 116, 139));
					DrawTextW(dc, L"Select a student from the list to preview their Digital Student ID.", -1,
						&client, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
				}
				EndPaint(hwnd, &paint);
				return 0;
			}
			if (message == WM_NCDESTROY)
				RemovePropW(hwnd, L"DFCAMCLP_PREVIEW_BITMAP");
			return DefWindowProcW(hwnd, message, wParam, lParam);
		}
		void ID_SetPictureBitmap(HWND preview, HBITMAP bitmap)
		{
			if (preview) SendMessageW(preview, ID_PICTURE_SET_BITMAP, 0, reinterpret_cast<LPARAM>(bitmap));
		}
		void ID_SetPage(HWND control, HWND page) { SetPropW(control, L"DFCAMCLP_PAGE", page); }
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
			static bool registered = false;
			if (!registered)
			{
				WNDCLASSEXW cls{}; cls.cbSize = sizeof(cls); cls.lpfnWndProc = ID_PictureProc;
				cls.hInstance = GetModuleHandleW(nullptr); cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
				cls.lpszClassName = ID_PICTURE_CLASS;
				registered = RegisterClassExW(&cls) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
			}
			if (!registered) return nullptr;
			HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, ID_PICTURE_CLASS, L"", WS_CHILD | WS_VISIBLE,
				x, y, w, h, owner, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
			ID_SetPage(c, page);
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
		HBITMAP ID_BitmapToDIBSection(Bitmap& src)
		{
			int w = static_cast<int>(src.GetWidth());
			int h = static_cast<int>(src.GetHeight());
			if (w <= 0 || h <= 0) return nullptr;
			BITMAPINFO bmi{};
			bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bmi.bmiHeader.biWidth = w;
			bmi.bmiHeader.biHeight = -h;
			bmi.bmiHeader.biPlanes = 1;
			bmi.bmiHeader.biBitCount = 32;
			bmi.bmiHeader.biCompression = BI_RGB;
			void* bits = nullptr;
			HDC screen = GetDC(nullptr);
			HBITMAP dib = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
			if (screen) ReleaseDC(nullptr, screen);
			if (!dib) return nullptr;
			HDC memDc = CreateCompatibleDC(nullptr);
			if (!memDc) { DeleteObject(dib); return nullptr; }
			HGDIOBJ oldBmp = SelectObject(memDc, dib);
			{
				Graphics g(memDc);
				g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
				g.DrawImage(&src, 0, 0, w, h);
			}
			SelectObject(memDc, oldBmp);
			DeleteDC(memDc);
			return dib;
		}
		void ID_DrawText(Graphics& g, const wchar_t* text, REAL x, REAL y, REAL w, REAL h, REAL size, Color color, INT style = FontStyleRegular)
		{
			FontFamily family(L"Segoe UI"); Font font(&family, size, style, UnitPixel); SolidBrush brush(color);
			g.DrawString(text, -1, &font, RectF(x, y, w, h), nullptr, &brush);
		}
		std::unique_ptr<Bitmap> ID_RenderCard(const StudentRecord& student, const DigitalStudentIdRecord& id, const std::wstring& academicYear, int width, int height)
		{
			auto bitmap = std::make_unique<Bitmap>(width, height, PixelFormat32bppARGB);
			Graphics g(bitmap.get()); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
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
				else { g.FillRectangle(&light, photo); ID_DrawText(g, L"No Photo", photo.X+58*sx, photo.Y+120*sy, 130*sx, 34*sy, 20*sx, Color(255,100,116,139)); }
			}
			else { g.FillRectangle(&light, photo); ID_DrawText(g, L"No Photo", photo.X+58*sx, photo.Y+120*sy, 130*sx, 34*sy, 20*sx, Color(255,100,116,139)); }
			Pen photoBorder(Color(255,37,99,235), 2.5f*sx); g.DrawRectangle(&photoBorder, photo.X, photo.Y, photo.Width, photo.Height);

			// Student Details
			std::wstring dispName = student.fullName;
			if (dispName.empty()) dispName = student.firstName + L" " + student.lastName;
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
			return bitmap;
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
		digitalIdEmptyLabel_ = ID_Label(window_, parent, 8018, L"No student records are available.", 280, 355, 390, 34, mediumFont_);
		ShowWindow(digitalIdEmptyLabel_, SW_HIDE);
		const wchar_t* headers[] = { L"Student ID", L"Name", L"Course", L"Year", L"Section", L"ID Status" };
		const int widths[] = { 80, 105, 70, 55, 55, 65 };
		for (int i = 0; i < 6; ++i) { LVCOLUMNW col{}; col.mask = LVCF_TEXT | LVCF_WIDTH; col.pszText = const_cast<LPWSTR>(headers[i]); col.cx = widths[i]; ListView_InsertColumn(digitalIdTable_, i, &col); }
		ID_Label(window_, parent, 8016, L"ID preview", 710, 78, 300, 24, headerFont_);
		ID_Picture(window_, parent, IDC_ID_PREVIEW, 710, 108, 470, 297);
		digitalIdStatusLabel_ = ID_Label(window_, parent, IDC_ID_STATUS_LABEL, L"Select a student to preview or manage their ID.", 710, 412, 465, 30, regularFont_);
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
		ID_Picture(window_, parent, IDC_MY_ID_PREVIEW, 350, 105, 800, 500);
		myDigitalIdStatusLabel_ = ID_Label(window_, parent, IDC_MY_ID_STATUS, L"", 350, 610, 800, 28, regularFont_);
		ID_Button(window_, parent, IDC_MY_ID_SAVE, L"Save My ID as PNG", 350, 642, 210, 38, mediumFont_);
		ID_Button(window_, parent, IDC_MY_ID_PRINT, L"Print My ID", 575, 642, 165, 38, regularFont_);
	}

	void Application::ShowAdminDigitalIdPage()
	{
		if (!hasCurrentAccount_ || currentAccount_.role != Role::Admin)
		{ MessageBoxW(window_, L"Access denied. Administrator privileges are required for Digital Student ID Management.", L"Access Control", MB_ICONWARNING); return; }
		ShowPage(pageDigitalId_); digitalIdSelectedStudentId_.clear(); digitalIdLastImagePath_.clear();
		ID_SetPictureBitmap(GetDlgItem(window_, IDC_ID_PREVIEW), nullptr);
		if (digitalIdPreviewBitmap_) { DeleteObject(digitalIdPreviewBitmap_); digitalIdPreviewBitmap_ = nullptr; }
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
		if (!students.empty())
		{
			ListView_SetItemState(digitalIdTable_, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
			digitalIdSelectedStudentId_ = students[0].studentId;
			PreviewSelectedDigitalId();
		}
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
			ID_SetPictureBitmap(GetDlgItem(window_, IDC_MY_ID_PREVIEW), nullptr);
			if (myDigitalIdPreviewBitmap_) { DeleteObject(myDigitalIdPreviewBitmap_); myDigitalIdPreviewBitmap_ = nullptr; }
			SetWindowTextW(myDigitalIdStatusLabel_, L"No active digital student ID is available. Please contact the school administrator.");
			return;
		}
		DigitalStudentIdRecord verified;
		if (!db_.ValidateDigitalStudentIdToken(id.token, verified) || verified.status != L"Active" || verified.studentId != ownId)
		{
			digitalIdLastImagePath_.clear();
			ID_SetPictureBitmap(GetDlgItem(window_, IDC_MY_ID_PREVIEW), nullptr);
			if (myDigitalIdPreviewBitmap_) { DeleteObject(myDigitalIdPreviewBitmap_); myDigitalIdPreviewBitmap_ = nullptr; }
			SetWindowTextW(myDigitalIdStatusLabel_, L"The QR reference could not be verified."); return;
		}
		RECT previewRect{}; GetClientRect(GetDlgItem(window_, IDC_MY_ID_PREVIEW), &previewRect);
		int pw = previewRect.right > 10 ? static_cast<int>(previewRect.right) : 800;
		int ph = previewRect.bottom > 10 ? static_cast<int>(previewRect.bottom) : 500;
		auto card = ID_RenderCard(*student, id, ID_LatestAcademicYear(db_, ownId), pw, ph);
		HWND preview = GetDlgItem(window_, IDC_MY_ID_PREVIEW);
		ID_SetPictureBitmap(preview, nullptr);
		if (myDigitalIdPreviewBitmap_) DeleteObject(myDigitalIdPreviewBitmap_);
		myDigitalIdPreviewBitmap_ = ID_BitmapToDIBSection(*card);
		if (myDigitalIdPreviewBitmap_)
		{
			ID_SetPictureBitmap(preview, myDigitalIdPreviewBitmap_);
			InvalidateRect(preview, nullptr, TRUE); UpdateWindow(preview);
		}
		SetWindowTextW(myDigitalIdStatusLabel_, L"Active ID loaded from the existing student record.");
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
		if (digitalIdEmptyLabel_)
		{
			if (row == 0)
			{
				std::wstring message = students.empty() ? L"No student records are available." : L"No students match the current search or filters.";
				SetWindowTextW(digitalIdEmptyLabel_, message.c_str()); ShowWindow(digitalIdEmptyLabel_, SW_SHOW); BringWindowToTop(digitalIdEmptyLabel_);
			}
			else ShowWindow(digitalIdEmptyLabel_, SW_HIDE);
		}
		if (!digitalIdSelectedStudentId_.empty())
		{
			PreviewSelectedDigitalId();
		}
		else if (row > 0)
		{
			ListView_SetItemState(digitalIdTable_, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
			wchar_t idText[256]{};
			ListView_GetItemText(digitalIdTable_, 0, 0, idText, 256);
			digitalIdSelectedStudentId_ = idText;
			PreviewSelectedDigitalId();
		}
		else
		{
			ID_SetPictureBitmap(GetDlgItem(window_, IDC_ID_PREVIEW), nullptr);
			if (digitalIdPreviewBitmap_) { DeleteObject(digitalIdPreviewBitmap_); digitalIdPreviewBitmap_ = nullptr; }
			SetWindowTextW(digitalIdStatusLabel_, L"No students match the current filters.");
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
		if (!student) { digitalIdSelectedStudentId_.clear(); return; }
		bool hasSavedId = db_.GetDigitalStudentId(student->studentId, id);
		if (!hasSavedId) id.status = L"Not issued";
		if (!hasSavedId || id.status != L"Active" || id.token.empty())
		{
			if (!hasSavedId) SetWindowTextW(digitalIdStatusLabel_, L"No ID issued yet. This is a profile preview; generate an ID to create its QR code.");
			else if (id.status == L"Active" && id.token.empty()) SetWindowTextW(digitalIdStatusLabel_, L"This Active ID has no readable QR token. Use Generate / Regenerate to repair it.");
			else SetWindowTextW(digitalIdStatusLabel_, (L"ID status: " + id.status + L". Generate / Regenerate an Active ID to display a QR code.").c_str());
			if (id.status == L"Active" && id.token.empty()) id.status = L"Token missing";
			RECT previewRect{}; GetClientRect(GetDlgItem(window_, IDC_ID_PREVIEW), &previewRect);
			int pw = previewRect.right > 10 ? static_cast<int>(previewRect.right) : 470;
			int ph = previewRect.bottom > 10 ? static_cast<int>(previewRect.bottom) : 297;
			auto card = ID_RenderCard(*student, id, ID_LatestAcademicYear(db_, student->studentId), pw, ph);
			HWND preview = GetDlgItem(window_, IDC_ID_PREVIEW);
			ID_SetPictureBitmap(preview, nullptr);
			if (digitalIdPreviewBitmap_) { DeleteObject(digitalIdPreviewBitmap_); digitalIdPreviewBitmap_ = nullptr; }
			digitalIdPreviewBitmap_ = ID_BitmapToDIBSection(*card);
			if (digitalIdPreviewBitmap_)
			{
				ID_SetPictureBitmap(preview, digitalIdPreviewBitmap_);
				InvalidateRect(preview, nullptr, TRUE); UpdateWindow(preview);
			}
			return;
		}
		DigitalStudentIdRecord verified;
		if (!db_.ValidateDigitalStudentIdToken(id.token, verified) || verified.studentId != student->studentId)
		{
			ID_SetPictureBitmap(GetDlgItem(window_, IDC_ID_PREVIEW), nullptr);
			if (digitalIdPreviewBitmap_) { DeleteObject(digitalIdPreviewBitmap_); digitalIdPreviewBitmap_ = nullptr; }
			SetWindowTextW(digitalIdStatusLabel_, L"The saved QR reference is invalid or belongs to another student."); return;
		}
		RECT previewRect{}; GetClientRect(GetDlgItem(window_, IDC_ID_PREVIEW), &previewRect);
		int pw = previewRect.right > 10 ? static_cast<int>(previewRect.right) : 470;
		int ph = previewRect.bottom > 10 ? static_cast<int>(previewRect.bottom) : 297;
		auto card = ID_RenderCard(*student, id, ID_LatestAcademicYear(db_, student->studentId), pw, ph);
		HWND preview = GetDlgItem(window_, IDC_ID_PREVIEW);
		ID_SetPictureBitmap(preview, nullptr);
		if (digitalIdPreviewBitmap_) DeleteObject(digitalIdPreviewBitmap_);
		digitalIdPreviewBitmap_ = ID_BitmapToDIBSection(*card);
		if (!digitalIdPreviewBitmap_)
		{
			SetWindowTextW(digitalIdStatusLabel_, L"The ID is Active, but Windows could not render its preview image.");
			return;
		}
		ID_SetPictureBitmap(preview, digitalIdPreviewBitmap_);
		InvalidateRect(preview, nullptr, TRUE); UpdateWindow(preview);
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
		if (!ID_SaveBitmap(*image, path)) { MessageBoxW(window_, L"The PNG ID image could not be saved.", L"Save Digital ID", MB_ICONERROR); return; }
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
