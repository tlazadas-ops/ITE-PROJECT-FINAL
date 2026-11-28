#include "Phase1App.h"

#include <bcrypt.h>
#include <dpapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>
#include <algorithm>
#include <cwctype>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace dfcamclp
{
	namespace
	{
		std::string Utf8(const std::wstring& value)
		{
			if (value.empty()) return {};
			int length = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
			std::string result(length, '\0');
			WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), length, nullptr, nullptr);
			return result;
		}

		std::wstring Wide(const std::string& value)
		{
			if (value.empty()) return {};
			int length = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
			std::wstring result(length, L'\0');
			MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), length);
			return result;
		}

		std::wstring Hex(const std::string& value)
		{
			std::wostringstream output;
			output << std::hex << std::setfill(L'0');
			for (unsigned char byte : value) output << std::setw(2) << static_cast<unsigned int>(byte);
			return output.str();
		}

		std::string Unhex(const std::wstring& value)
		{
			if (value.size() % 2 != 0) return {};
			std::string result;
			result.reserve(value.size() / 2);
			for (size_t i = 0; i < value.size(); i += 2)
			{
				wchar_t* end = nullptr;
				unsigned long number = wcstoul(value.substr(i, 2).c_str(), &end, 16);
				if (end == nullptr || *end != L'\0' || number > 255) return {};
				result.push_back(static_cast<char>(number));
			}
			return result;
		}

		std::vector<std::wstring> Split(const std::wstring& value, wchar_t delimiter)
		{
			std::vector<std::wstring> values;
			std::wstringstream input(value);
			std::wstring item;
			while (std::getline(input, item, delimiter)) values.push_back(item);
			return values;
		}

		bool Protect(const std::string& plain, std::vector<BYTE>& protectedData, std::wstring& error)
		{
			DATA_BLOB input{ static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(plain.data())) };
			DATA_BLOB output{};
			if (!CryptProtectData(&input, L"DFCAMCLP Phase 1", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
			{
				error = L"Windows could not protect the local account store.";
				return false;
			}
			protectedData.assign(output.pbData, output.pbData + output.cbData);
			LocalFree(output.pbData);
			return true;
		}

		bool Unprotect(const std::vector<BYTE>& protectedData, std::string& plain, std::wstring& error)
		{
			DATA_BLOB input{ static_cast<DWORD>(protectedData.size()), const_cast<BYTE*>(protectedData.data()) };
			DATA_BLOB output{};
			if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
			{
				error = L"The local account store cannot be opened on this Windows user account.";
				return false;
			}
			plain.assign(reinterpret_cast<char*>(output.pbData), output.cbData);
			LocalFree(output.pbData);
			return true;
		}

		std::wstring StoragePath()
		{
			PWSTR folder = nullptr;
			std::wstring result;
			if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder)))
			{
				result = folder;
				CoTaskMemFree(folder);
				result += L"\\DFCAMCLP";
				CreateDirectoryW(result.c_str(), nullptr);
				result += L"\\StudentRecordSystem";
				CreateDirectoryW(result.c_str(), nullptr);
				result += L"\\data";
				CreateDirectoryW(result.c_str(), nullptr);
				result += L"\\accounts.txt";
			}
			return result;
		}

		std::wstring LegacyStoragePath()
		{
			PWSTR folder = nullptr;
			std::wstring result;
			if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder)))
			{
				result = folder;
				CoTaskMemFree(folder);
				result += L"\\DFCAMCLP\\accounts.dat";
			}
			return result;
		}

		bool RandomBytes(std::vector<BYTE>& bytes)
		{
			return BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
		}
	}

	std::wstring ToLower(std::wstring value)
	{
		std::transform(value.begin(), value.end(), value.begin(), [](wchar_t character) { return static_cast<wchar_t>(towlower(character)); });
		return value;
	}

	std::wstring NewId()
	{
		GUID guid{};
		CoCreateGuid(&guid);
		wchar_t buffer[40]{};
		StringFromGUID2(guid, buffer, 40);
		return buffer;
	}

	std::wstring CurrentUtc()
	{
		SYSTEMTIME time{};
		GetSystemTime(&time);
		wchar_t buffer[32]{};
		swprintf_s(buffer, L"%04u-%02u-%02uT%02u:%02u:%02uZ", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
		return buffer;
	}

	std::wstring CurrentDateIso()
	{
		SYSTEMTIME time{};
		GetLocalTime(&time);
		wchar_t buffer[32]{};
		swprintf_s(buffer, L"%04u-%02u-%02u", time.wYear, time.wMonth, time.wDay);
		return buffer;
	}

	bool IsValidUsername(const std::wstring& username)
	{
		if (username.size() < 3 || username.size() > 64) return false;
		return std::all_of(username.begin(), username.end(), [](wchar_t c) { return iswalnum(c) || c == L'.' || c == L'_' || c == L'-'; });
	}

	bool IsValidPassword(const std::wstring& password)
	{
		if (password.size() < 8 || password.size() > 128) return false;
		bool upper = false, lower = false, digit = false;
		for (wchar_t c : password)
		{
			upper = upper || iswupper(c) != 0;
			lower = lower || iswlower(c) != 0;
			digit = digit || iswdigit(c) != 0;
		}
		return upper && lower && digit;
	}

	bool IsValidEmail(const std::wstring& email)
	{
		if (email.size() < 5 || email.size() > 100) return false;
		size_t at = email.find(L'@');
		if (at == std::wstring::npos || at == 0 || at == email.size() - 1) return false;
		if (email.find(L'@', at + 1) != std::wstring::npos) return false; // Only one @
		size_t dot = email.find(L'.', at + 1);
		if (dot == std::wstring::npos || dot == at + 1 || dot == email.size() - 1) return false;
		for (wchar_t c : email)
		{
			if (c <= 32 || c >= 127) return false;
			if (c == L' ' || c == L',' || c == L';' || c == L'\\' || c == L'/' || c == L'<' || c == L'>' || c == L'(' || c == L')' || c == L'[' || c == L']')
				return false;
		}
		return true;
	}

	bool IsValidDate(const std::wstring& date)
	{
		if (date.size() != 10) return false;
		if ((date[4] != L'-' && date[4] != L'/') || (date[7] != L'-' && date[7] != L'/')) return false;
		if (date[4] != date[7]) return false;
		for (int i : { 0, 1, 2, 3, 5, 6, 8, 9 })
		{
			if (!iswdigit(date[i])) return false;
		}
		int year = _wtoi(date.substr(0, 4).c_str());
		int month = _wtoi(date.substr(5, 2).c_str());
		int day = _wtoi(date.substr(8, 2).c_str());
		if (year < 1920 || year > 2099) return false;
		if (month < 1 || month > 12) return false;
		static constexpr int daysPerMonth[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
		int maxDay = daysPerMonth[month - 1];
		bool leapYear = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
		if (month == 2 && leapYear) maxDay = 29;
		if (day < 1 || day > maxDay) return false;
		return true;
	}

	bool HashPassword(const std::wstring& password, std::wstring& salt, std::wstring& hash, std::wstring& error)
	{
		std::vector<BYTE> saltBytes(16), hashBytes(32);
		if (!RandomBytes(saltBytes)) { error = L"Could not create a secure password salt."; return false; }
		BCRYPT_ALG_HANDLE algorithm = nullptr;
		NTSTATUS status = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG);
		if (status != 0) { error = L"Windows password hashing is unavailable."; return false; }
		std::string passwordBytes = Utf8(password);
		status = BCryptDeriveKeyPBKDF2(algorithm, reinterpret_cast<PUCHAR>(passwordBytes.data()), static_cast<ULONG>(passwordBytes.size()), saltBytes.data(), static_cast<ULONG>(saltBytes.size()), 120000, hashBytes.data(), static_cast<ULONG>(hashBytes.size()), 0);
		BCryptCloseAlgorithmProvider(algorithm, 0);
		if (status != 0) { error = L"Could not hash the password securely."; return false; }
		salt = Hex(std::string(reinterpret_cast<char*>(saltBytes.data()), saltBytes.size()));
		hash = Hex(std::string(reinterpret_cast<char*>(hashBytes.data()), hashBytes.size()));
		return true;
	}

	bool VerifyPassword(const std::wstring& password, const std::wstring& salt, const std::wstring& expectedHash)
	{
		std::string saltBytes = Unhex(salt);
		std::string expectedBytes = Unhex(expectedHash);
		if (saltBytes.size() != 16 || expectedBytes.size() != 32) return false;
		std::vector<BYTE> derived(32);
		BCRYPT_ALG_HANDLE algorithm = nullptr;
		if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) return false;
		std::string passwordBytes = Utf8(password);
		NTSTATUS status = BCryptDeriveKeyPBKDF2(algorithm, reinterpret_cast<PUCHAR>(passwordBytes.data()), static_cast<ULONG>(passwordBytes.size()), reinterpret_cast<PUCHAR>(saltBytes.data()), static_cast<ULONG>(saltBytes.size()), 120000, derived.data(), static_cast<ULONG>(derived.size()), 0);
		BCryptCloseAlgorithmProvider(algorithm, 0);
		if (status != 0) return false;
		unsigned char difference = 0;
		for (size_t i = 0; i < derived.size(); ++i)
			difference |= static_cast<unsigned char>(derived[i] ^ static_cast<unsigned char>(expectedBytes[i]));
		return difference == 0;
	}

	bool AccountStore::Load(std::wstring& error)
	{
		storagePath_ = StoragePath();
		accounts_.clear();
		students_.clear();
		if (storagePath_.empty()) { error = L"Could not locate the Windows local application data folder."; return false; }
		std::string plain;
		bool importedLegacy = false;
		std::ifstream input(storagePath_, std::ios::binary);
		if (input)
		{
			plain.assign((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
			if (plain.empty()) { error = L"The text account file is empty or damaged."; return false; }
		}
		else
		{
			std::ifstream legacy(LegacyStoragePath(), std::ios::binary);
			if (!legacy) return true;
			std::vector<BYTE> encrypted((std::istreambuf_iterator<char>(legacy)), std::istreambuf_iterator<char>());
			if (encrypted.empty() || !Unprotect(encrypted, plain, error)) return false;
			importedLegacy = true;
		}
		std::wstringstream lines(Wide(plain));
		std::wstring line;
		while (std::getline(lines, line))
		{
			auto fields = Split(line, L'|');
			if (fields.empty()) continue;
			if (fields[0] == L"S" && fields.size() == 3)
			{
				StudentRecord student;
				student.studentId = Wide(Unhex(fields[1]));
				student.fullName = Wide(Unhex(fields[2]));
				// Split into first and last name if possible
				size_t space = student.fullName.find(L' ');
				if (space != std::wstring::npos)
				{
					student.firstName = student.fullName.substr(0, space);
					student.lastName = student.fullName.substr(space + 1);
				}
				else
				{
					student.firstName = student.fullName;
				}
				students_.push_back(std::move(student));
			}
			else if (fields[0] == L"S" && fields.size() == 17)
			{
				StudentRecord student;
				student.studentId = Wide(Unhex(fields[1]));
				student.firstName = Wide(Unhex(fields[2]));
				student.middleName = Wide(Unhex(fields[3]));
				student.lastName = Wide(Unhex(fields[4]));
				student.fullName = Wide(Unhex(fields[5]));
				student.gender = Wide(Unhex(fields[6]));
				student.dateOfBirth = Wide(Unhex(fields[7]));
				student.email = Wide(Unhex(fields[8]));
				student.contactNumber = Wide(Unhex(fields[9]));
				student.address = Wide(Unhex(fields[10]));
				student.program = Wide(Unhex(fields[11]));
				student.yearLevel = Wide(Unhex(fields[12]));
				student.section = Wide(Unhex(fields[13]));
				student.academicStatus = Wide(Unhex(fields[14]));
				student.enrollmentDate = Wide(Unhex(fields[15]));
				student.profilePicturePath = Wide(Unhex(fields[16]));

				if (student.fullName.empty() && (!student.firstName.empty() || !student.lastName.empty()))
				{
					student.fullName = student.firstName + (student.middleName.empty() ? L"" : (L" " + student.middleName)) + L" " + student.lastName;
				}

				students_.push_back(std::move(student));
			}
			else if (fields[0] == L"A" && (fields.size() == 9 || fields.size() == 10))
			{
				Account account;
				account.accountId = Wide(Unhex(fields[1]));
				account.username = Wide(Unhex(fields[2]));
				account.passwordSalt = fields[3];
				account.passwordHash = fields[4];
				if (fields[5] == L"ADMIN") account.role = Role::Admin;
				else if (fields[5] == L"TEACHER") account.role = Role::Teacher;
				else if (fields[5] == L"REGISTRAR") account.role = Role::Registrar;
				else account.role = Role::Student;
				account.active = fields[6] == L"1";
				account.linkedStudentId = Wide(Unhex(fields[7]));
				account.profilePicturePath = Wide(Unhex(fields[8]));
				account.createdUtc = fields.size() == 10 ? Wide(Unhex(fields[9])) : L"";
				accounts_.push_back(std::move(account));
			}
		}
		if (importedLegacy && !Save(error)) return false;
		return true;
	}

	bool AccountStore::Save(std::wstring& error) const
	{
		std::wstring path = storagePath_.empty() ? StoragePath() : storagePath_;
		std::wostringstream content;
		content << L"DFCAMCLP-PHASE1-TEXT-1\n";
		for (const auto& student : students_)
		{
			content << L"S|"
				<< Hex(Utf8(student.studentId)) << L"|"
				<< Hex(Utf8(student.firstName)) << L"|"
				<< Hex(Utf8(student.middleName)) << L"|"
				<< Hex(Utf8(student.lastName)) << L"|"
				<< Hex(Utf8(student.fullName)) << L"|"
				<< Hex(Utf8(student.gender)) << L"|"
				<< Hex(Utf8(student.dateOfBirth)) << L"|"
				<< Hex(Utf8(student.email)) << L"|"
				<< Hex(Utf8(student.contactNumber)) << L"|"
				<< Hex(Utf8(student.address)) << L"|"
				<< Hex(Utf8(student.program)) << L"|"
				<< Hex(Utf8(student.yearLevel)) << L"|"
				<< Hex(Utf8(student.section)) << L"|"
				<< Hex(Utf8(student.academicStatus)) << L"|"
				<< Hex(Utf8(student.enrollmentDate)) << L"|"
				<< Hex(Utf8(student.profilePicturePath)) << L"\n";
		}
		for (const auto& account : accounts_)
		{
			content << L"A|"
				<< Hex(Utf8(account.accountId)) << L"|"
				<< Hex(Utf8(account.username)) << L"|"
				<< account.passwordSalt << L"|"
				<< account.passwordHash << L"|"
				<< (account.role == Role::Admin ? L"ADMIN" : account.role == Role::Teacher ? L"TEACHER" : account.role == Role::Registrar ? L"REGISTRAR" : L"STUDENT") << L"|"
				<< (account.active ? L"1" : L"0") << L"|"
				<< Hex(Utf8(account.linkedStudentId)) << L"|"
				<< Hex(Utf8(account.profilePicturePath)) << L"|"
				<< Hex(Utf8(account.createdUtc)) << L"\n";
		}
		std::string plain = Utf8(content.str());
		std::vector<BYTE> textBytes(plain.begin(), plain.end());
		size_t separator = path.find_last_of(L"\\/");
		std::wstring folder = separator == std::wstring::npos ? L"." : path.substr(0, separator);
		wchar_t tempPath[MAX_PATH]{};
		if (!GetTempFileNameW(folder.c_str(), L"DFC", 0, tempPath))
		{
			error = L"Could not create a temporary account-store file.";
			return false;
		}
		HANDLE file = CreateFileW(tempPath, GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			DeleteFileW(tempPath);
			error = L"Could not write the local account store.";
			return false;
		}
		bool written = true;
		size_t offset = 0;
		while (offset < textBytes.size())
		{
			DWORD chunk = static_cast<DWORD>((std::min)(textBytes.size() - offset, static_cast<size_t>(64 * 1024)));
			DWORD bytesWritten = 0;
			if (!WriteFile(file, textBytes.data() + offset, chunk, &bytesWritten, nullptr) || bytesWritten != chunk)
			{ written = false; break; }
			offset += bytesWritten;
		}
		if (written) written = FlushFileBuffers(file) != FALSE;
		CloseHandle(file);
		if (!written || !MoveFileExW(tempPath, path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			DeleteFileW(tempPath);
			error = L"Could not safely replace the local account store.";
			return false;
		}
		return true;
	}

	bool AccountStore::IsInitialized() const { return !accounts_.empty() || !students_.empty(); }
	bool AccountStore::HasAdmin() const { return std::any_of(accounts_.begin(), accounts_.end(), [](const Account& a) { return a.role == Role::Admin; }); }
	bool AccountStore::UsernameExists(const std::wstring& username) const { auto normalized = ToLower(username); return std::any_of(accounts_.begin(), accounts_.end(), [&](const Account& a) { return ToLower(a.username) == normalized; }); }
	bool AccountStore::StudentHasAccount(const std::wstring& studentId) const { return std::any_of(accounts_.begin(), accounts_.end(), [&](const Account& a) { return a.role == Role::Student && ToLower(a.linkedStudentId) == ToLower(studentId); }); }
	const StudentRecord* AccountStore::FindStudent(const std::wstring& studentId) const
	{
		std::wstring target = ToLower(studentId);
		for (const auto& s : students_) if (ToLower(s.studentId) == target) return &s;
		return nullptr;
	}

	std::wstring AccountStore::GenerateNextStudentId() const
	{
		SYSTEMTIME st{};
		GetLocalTime(&st);
		int currentYear = st.wYear;
		int maxSeq = 0;

		std::wstring yearPrefix = std::to_wstring(currentYear) + L"-";

		for (const auto& s : students_)
		{
			if (s.studentId.rfind(yearPrefix, 0) == 0)
			{
				std::wstring seqStr = s.studentId.substr(yearPrefix.size());
				try
				{
					int seq = std::stoi(seqStr);
					if (seq > maxSeq) maxSeq = seq;
				}
				catch (...) {}
			}
		}

		wchar_t buffer[32]{};
		swprintf_s(buffer, L"%04d-%04d", currentYear, maxSeq + 1);
		return buffer;
	}

	bool AccountStore::AddStudent(const StudentRecord& student, std::wstring& error)
	{
		if (student.studentId.empty())
		{
			error = L"Student ID cannot be empty.";
			return false;
		}
		if (FindStudent(student.studentId))
		{
			error = L"Student ID already exists in the records.";
			return false;
		}
		students_.push_back(student);
		return true;
	}

	bool AccountStore::UpdateStudent(const std::wstring& oldStudentId, const StudentRecord& student, std::wstring& error)
	{
		if (ToLower(oldStudentId) != ToLower(student.studentId))
		{
			if (FindStudent(student.studentId))
			{
				error = L"Student ID already belongs to another student.";
				return false;
			}
		}

		for (auto& existing : students_)
		{
			if (ToLower(existing.studentId) == ToLower(oldStudentId))
			{
				existing = student;
				// If student ID changed, update linked accounts so relationship is never broken
				if (ToLower(oldStudentId) != ToLower(student.studentId))
				{
					for (auto& account : accounts_)
					{
						if (ToLower(account.linkedStudentId) == ToLower(oldStudentId))
						{
							account.linkedStudentId = student.studentId;
						}
					}
				}
				return true;
			}
		}
		error = L"The student record could not be found.";
		return false;
	}

	bool AccountStore::UpdateStudent(const StudentRecord& student, std::wstring& error)
	{
		return UpdateStudent(student.studentId, student, error);
	}

	bool AccountStore::HasLinkedAccount(const std::wstring& studentId) const
	{
		std::wstring target = ToLower(studentId);
		return std::any_of(accounts_.begin(), accounts_.end(), [&](const Account& account) { return ToLower(account.linkedStudentId) == target; });
	}

	bool AccountStore::DeleteStudent(const std::wstring& studentId, std::wstring& error)
	{
		if (HasLinkedAccount(studentId))
		{
			error = L"This student is linked to an existing user account. To preserve data integrity and academic history, change their status to 'Inactive' instead of deleting.";
			return false;
		}
		std::wstring target = ToLower(studentId);
		auto found = std::remove_if(students_.begin(), students_.end(), [&](const StudentRecord& student) { return ToLower(student.studentId) == target; });
		if (found == students_.end())
		{
			error = L"The student record could not be found.";
			return false;
		}
		students_.erase(found, students_.end());
		return true;
	}

	std::vector<StudentRecord> AccountStore::FilterStudents(const std::wstring& search, const std::wstring& program, const std::wstring& yearLevel, const std::wstring& status) const
	{
		std::vector<StudentRecord> result;
		std::wstring needle = ToLower(search);
		while (!needle.empty() && needle.front() == L' ') needle.erase(needle.begin());
		while (!needle.empty() && needle.back() == L' ') needle.pop_back();

		for (const auto& student : students_)
		{
			if (!needle.empty())
			{
				std::wstring idLower = ToLower(student.studentId);
				std::wstring firstLower = ToLower(student.firstName);
				std::wstring lastLower = ToLower(student.lastName);
				std::wstring fullLower = ToLower(student.fullName);

				bool matchesSearch = (idLower.find(needle) != std::wstring::npos) ||
									 (firstLower.find(needle) != std::wstring::npos) ||
									 (lastLower.find(needle) != std::wstring::npos) ||
									 (fullLower.find(needle) != std::wstring::npos);
				if (!matchesSearch) continue;
			}

			if (!program.empty() && program != L"All" && program != L"All Courses" && student.program != program)
				continue;
			if (!yearLevel.empty() && yearLevel != L"All" && yearLevel != L"All Years" && student.yearLevel != yearLevel)
				continue;
			if (!status.empty() && status != L"All" && status != L"All Status" && student.academicStatus != status)
				continue;

			result.push_back(student);
		}
		return result;
	}

	bool AccountStore::AddAccount(const Account& account, std::wstring& error)
	{
		if (UsernameExists(account.username)) { error = L"That username is already in use."; return false; }
		accounts_.push_back(account);
		return true;
	}

	bool AccountStore::RemoveAccount(const std::wstring& accountId, std::wstring& error)
	{
		auto found = std::remove_if(accounts_.begin(), accounts_.end(), [&](const Account& account) { return account.accountId == accountId; });
		if (found == accounts_.end()) { error = L"The account could not be found."; return false; }
		accounts_.erase(found, accounts_.end());
		return true;
	}

	bool AccountStore::UpdateAccount(const Account& account, std::wstring& error)
	{
		for (auto& existing : accounts_)
		{
			if (existing.accountId == account.accountId)
			{
				existing = account;
				return Save(error);
			}
		}
		error = L"The account could not be found.";
		return false;
	}

	LoginResult AccountStore::Authenticate(const std::wstring& username, const std::wstring& password) const
	{
		for (const auto& account : accounts_)
		{
			if (ToLower(account.username) == ToLower(username))
			{
				if (!account.active) return { false, L"This account is inactive. Contact a DFCAMCLP administrator.", {} };
				if (!VerifyPassword(password, account.passwordSalt, account.passwordHash)) return { false, L"Incorrect username or password.", {} };
				return { true, L"", account };
			}
		}
		return { false, L"Incorrect username or password.", {} };
	}
}
