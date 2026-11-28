#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <map>
#include <commctrl.h>

namespace dfcamclp
{
	enum class Role
	{
		Admin,
		Student,
		Teacher,
		Registrar
	};

	struct StudentRecord
	{
		std::wstring studentId;
		std::wstring firstName;
		std::wstring middleName;
		std::wstring lastName;
		std::wstring fullName;
		std::wstring gender;
		std::wstring dateOfBirth;
		std::wstring email;
		std::wstring contactNumber;
		std::wstring address;
		std::wstring program;
		std::wstring yearLevel;
		std::wstring section;
		std::wstring academicStatus;
		std::wstring enrollmentDate;
		std::wstring profilePicturePath;
	};

	struct DigitalStudentIdRecord
	{
		std::wstring studentId;
		std::wstring token;
		std::wstring status;
		std::wstring createdAt;
	};

	struct AchievementRecord
	{
		int64_t achievementId = 0;
		std::wstring studentId;
		std::wstring title;
		std::wstring description;
		std::wstring academicYear;
		std::wstring semester;
		std::wstring dateAwarded;
		std::wstring recognition;
	};

	struct ActivityLogRecord
	{
		int64_t logId = 0;
		std::wstring accountId;
		std::wstring username;
		std::wstring role;
		std::wstring action;
		std::wstring module;
		std::wstring details;
		std::wstring createdAt;
	};

	struct TeacherProfileRecord
	{
		std::wstring teacherId;       // Matches accountId
		std::wstring fullName;
		std::wstring email;
		std::wstring contactNumber;
		std::wstring department;
		std::wstring status;          // Active, Inactive
		std::wstring createdAt;
		std::wstring employeeId;
		std::wstring specialization;
	};

	struct TeacherAssignmentRecord
	{
		int64_t assignmentId = 0;
		std::wstring teacherId;
		std::wstring subjectCode;
		std::wstring section;
		std::wstring academicYear;
		std::wstring semester;
		std::wstring createdAt;
	};

	struct TeacherRequestRecord
	{
		int64_t requestId = 0;
		std::wstring teacherId;
		std::wstring teacherName;
		std::wstring studentId;
		std::wstring subjectCode;
		std::wstring requestType;     // "Grade Change", "Attendance Correction", "Student Info Correction"
		std::wstring originalValues;
		std::wstring proposedValues;
		std::wstring reason;
		std::wstring status;          // "Pending", "Approved", "Rejected"
		std::wstring submittedAt;
		std::wstring reviewedBy;
		std::wstring reviewedAt;
		std::wstring adminRemarks;
	};

	// Phase 13: student document requests and lost-and-found services.
	struct DocumentRequestRecord
	{
		std::wstring requestId;
		std::wstring studentId;
		std::wstring studentName;
		std::wstring documentType;
		std::wstring purpose;
		std::wstring requestDate;
		std::wstring status;
		std::wstring remarks;
		std::wstring submittedAt;
		std::wstring updatedAt;
		std::wstring processedBy;
		std::wstring processedAt;
		std::wstring releasedAt;
	};

	struct LostFoundRecord
	{
		std::wstring itemId;
		std::wstring reportedBy;
		std::wstring reporterName;
		std::wstring itemName;
		std::wstring category;
		std::wstring description;
		std::wstring reportType;
		std::wstring location;
		std::wstring incidentDate;
		std::wstring imagePath;
		std::wstring status;
		std::wstring createdAt;
		std::wstring updatedAt;
		std::wstring resolvedAt;
	};

	struct LostFoundClaimRecord
	{
		std::wstring claimId;
		std::wstring itemId;
		std::wstring claimantStudentId;
		std::wstring claimantName;
		std::wstring claimDescription;
		std::wstring verificationRemarks;
		std::wstring status;
		std::wstring submittedAt;
		std::wstring reviewedAt;
		std::wstring reviewedBy;
	};

	struct PortfolioViewControls
	{
		HWND profilePicture = nullptr;
		HWND fullName = nullptr;
		HWND studentId = nullptr;
		HWND program = nullptr;
		HWND yearLevel = nullptr;
		HWND section = nullptr;
		HWND academicStatus = nullptr;
	HWND email = nullptr;
	HWND contactNumber = nullptr;
		HWND gwa = nullptr;
		HWND units = nullptr;
		HWND gradeCount = nullptr;
		HWND attendancePresent = nullptr;
		HWND attendanceLate = nullptr;
		HWND attendanceAbsent = nullptr;
		HWND attendanceExcused = nullptr;
		HWND attendancePercent = nullptr;
		HWND gradesTable = nullptr;
		HWND achievementsTable = nullptr;
		HWND gradesEmpty = nullptr;
		HWND achievementsEmpty = nullptr;
		HBITMAP profileBitmap = nullptr;
	};

	// -------------------------------------------------------------------------
	// Phase 4: Academic Grade Record
	// -------------------------------------------------------------------------
	struct GradeRecord
	{
		int64_t gradeId = 0;
		std::wstring studentId;
		std::wstring studentName;
		std::wstring subjectCode;
		std::wstring subjectName;
		double units = 3.0;
		double grade = 1.0;
		std::wstring semester;       // e.g. "1st Semester", "2nd Semester", "Summer"
		std::wstring academicYear;   // e.g. "2025-2026"
		std::wstring createdAt;
		std::wstring updatedAt;
	};

	// -------------------------------------------------------------------------
	// Phase 6: Attendance Record
	// -------------------------------------------------------------------------
	struct AttendanceRecord
	{
		int64_t attendanceId = 0;
		std::wstring studentId;
		std::wstring studentName;
		std::wstring course;
		std::wstring yearLevel;
		std::wstring section;
		std::wstring attendanceDate;   // ISO: YYYY-MM-DD
		std::wstring timeIn;           // HH:MM
		std::wstring timeOut;          // HH:MM
		std::wstring status;           // Present | Late | Absent | Excused
		std::wstring remarks;
		std::wstring createdAt;
		std::wstring updatedAt;
	};

	struct AttendanceSummary
	{
		int presentDays  = 0;
		int lateDays     = 0;
		int absentDays   = 0;
		int excusedDays  = 0;
		double attendancePct = 0.0;
	};

	// -------------------------------------------------------------------------
	// Phase 7: Academic Ranking Entry
	// -------------------------------------------------------------------------
	struct RankingEntry
	{
		std::wstring studentId;
		std::wstring studentName;
		std::wstring program;
		std::wstring yearLevel;
		std::wstring section;
		std::wstring academicStatus;
		double gwa = 0.0;
		double totalUnits = 0.0;
		int rank = 0;
	};

	// -------------------------------------------------------------------------
	// Phase 8: Digital Report Card Data
	// -------------------------------------------------------------------------
	struct ReportCardData
	{
		std::wstring studentId;
		std::wstring studentName;
		std::wstring program;
		std::wstring yearLevel;
		std::wstring section;
		std::wstring academicStatus;
		std::wstring semester;
		std::wstring academicYear;
		double gwa = 0.0;
		double totalUnits = 0.0;
		int rank = 0;
		bool hasGrades = false;
		std::vector<GradeRecord> grades;
	};

	// -------------------------------------------------------------------------
	// Phase 5: Academic Performance Analytics Structures
	// -------------------------------------------------------------------------
	struct AnalyticsSummary
	{
		int totalStudentsWithGrades = 0;
		int totalStudentsComplete = 0;
		int totalStudentsIncomplete = 0;
		double overallAverageGwa = 0.0;
		double totalUnitsEarned = 0.0;
	};

	struct GwaBracket
	{
		std::wstring label;          // e.g. "1.00 - 1.49"
		std::wstring title;          // e.g. "Excellent"
		int count = 0;
		double percentage = 0.0;
	};

	struct CategoryAverage
	{
		std::wstring category;       // Program, Year, Semester, or Subject Code
		std::wstring subLabel;       // Subject Name or description
		double averageGwa = 0.0;
		int count = 0;               // Student count or record count
		double totalUnits = 0.0;
	};

	struct StudentTermPerformance
	{
		std::wstring semester;
		std::wstring academicYear;
		double termGwa = 0.0;
		double termUnits = 0.0;
		int subjectCount = 0;
	};

	struct Account
	{
		std::wstring accountId;
		std::wstring username;
		std::wstring passwordSalt;
		std::wstring passwordHash;
		Role role = Role::Student;
		bool active = true;
		std::wstring linkedStudentId;
		std::wstring profilePicturePath;
		std::wstring createdUtc;
	};

	struct LoginResult
	{
		bool success = false;
		std::wstring message;
		Account account;
	};

	class AccountStore
	{
	public:
		bool Load(std::wstring& error);
		bool Save(std::wstring& error) const;
		bool IsInitialized() const;
		bool HasAdmin() const;
		bool UsernameExists(const std::wstring& username) const;
		bool StudentHasAccount(const std::wstring& studentId) const;
		const StudentRecord* FindStudent(const std::wstring& studentId) const;
		std::wstring GenerateNextStudentId() const;
		bool AddStudent(const StudentRecord& student, std::wstring& error);
		bool UpdateStudent(const StudentRecord& student, std::wstring& error);
		bool UpdateStudent(const std::wstring& oldStudentId, const StudentRecord& student, std::wstring& error);
		bool DeleteStudent(const std::wstring& studentId, std::wstring& error);
		bool HasLinkedAccount(const std::wstring& studentId) const;
		std::vector<StudentRecord> FilterStudents(const std::wstring& search, const std::wstring& program, const std::wstring& yearLevel, const std::wstring& status) const;
		bool AddAccount(const Account& account, std::wstring& error);
		bool RemoveAccount(const std::wstring& accountId, std::wstring& error);
		LoginResult Authenticate(const std::wstring& username, const std::wstring& password) const;
		bool UpdateAccount(const Account& account, std::wstring& error);
		const std::vector<Account>& Accounts() const { return accounts_; }
		const std::vector<StudentRecord>& Students() const { return students_; }
		const std::wstring& Path() const { return storagePath_; }

	private:
		std::wstring storagePath_;
		std::vector<Account> accounts_;
		std::vector<StudentRecord> students_;
	};

	// -------------------------------------------------------------------------
	// Phase 3: text-file-backed student and academic record storage.
	// Accounts remain in the DPAPI-encrypted accounts.dat file.
	// -------------------------------------------------------------------------
	class StudentDatabase
	{
	public:
		bool Open(std::wstring& error);
		void Close();
		const std::wstring& Path() const;

		// Called once on startup to migrate existing in-memory records from AccountStore
		bool MigrateFromStore(const std::vector<StudentRecord>& records, std::wstring& error);

		// CRUD
		bool InsertOrReplace(const StudentRecord& record, std::wstring& error);
		bool UpdateRecord(const std::wstring& oldStudentId, const StudentRecord& record, std::wstring& error);
		bool DeleteRecord(const std::wstring& studentId, std::wstring& error);
		bool Exists(const std::wstring& studentId) const;

		// Query
		std::vector<StudentRecord> LoadAll() const;
		std::vector<StudentRecord> Search(
			const std::wstring& text,
			const std::wstring& program,
			const std::wstring& yearLevel,
			const std::wstring& status) const;
		const StudentRecord* FindById(const std::wstring& studentId) const;
		int CountAll() const;
		int CountActive() const;
		bool GetDigitalStudentId(const std::wstring& studentId, DigitalStudentIdRecord& record) const;
		bool IssueDigitalStudentId(const std::wstring& studentId, const std::wstring& token, std::wstring& error);
		bool SetDigitalStudentIdStatus(const std::wstring& studentId, const std::wstring& status, std::wstring& error);
		bool ValidateDigitalStudentIdToken(const std::wstring& token, DigitalStudentIdRecord& record) const;

		// Phase 10: Student portfolio achievements
		std::vector<AchievementRecord> GetAchievements(const std::wstring& studentId) const;
		bool AddAchievement(AchievementRecord& record, std::wstring& error);
		bool UpdateAchievement(const AchievementRecord& record, std::wstring& error);
		bool DeleteAchievement(int64_t achievementId, std::wstring& error);

		// Phase 11: read-only audit log UI, append-only writes from successful actions.
		bool AddActivityLog(const ActivityLogRecord& record, std::wstring& error);
		std::vector<ActivityLogRecord> SearchActivityLogs(
			const std::wstring& userSearch,
			const std::wstring& activitySearch,
			const std::wstring& role,
			const std::wstring& module,
			const std::wstring& dateFrom,
			const std::wstring& dateTo,
			bool newestFirst,
			std::wstring& error) const;

		// Phase 4: Grade Management
		bool AddGrade(const GradeRecord& record, std::wstring& error);
		bool UpdateGrade(const GradeRecord& record, std::wstring& error);
		bool DeleteGrade(int64_t gradeId, std::wstring& error);
		bool GradeExists(const std::wstring& studentId, const std::wstring& subjectCode, const std::wstring& semester, const std::wstring& academicYear, int64_t excludeGradeId = 0) const;
		std::vector<GradeRecord> GetGrades(const std::wstring& studentId, const std::wstring& semester = L"", const std::wstring& academicYear = L"") const;
		const GradeRecord* FindGradeById(int64_t gradeId) const;
		bool HasGrades(const std::wstring& studentId) const;
		double ComputeGWA(const std::vector<GradeRecord>& grades, double& totalUnits) const;

		// Phase 5: Academic Performance Analytics
		AnalyticsSummary GetAnalyticsSummary(const std::wstring& yr = L"", const std::wstring& sem = L"", const std::wstring& course = L"", const std::wstring& yrLvl = L"") const;
		std::vector<GwaBracket> GetGwaDistribution(const std::wstring& yr = L"", const std::wstring& sem = L"", const std::wstring& course = L"", const std::wstring& yrLvl = L"") const;
		std::vector<CategoryAverage> GetCoursePerformance(const std::wstring& yr = L"", const std::wstring& sem = L"", const std::wstring& yrLvl = L"") const;
		std::vector<CategoryAverage> GetYearLevelPerformance(const std::wstring& yr = L"", const std::wstring& sem = L"", const std::wstring& course = L"") const;
		std::vector<CategoryAverage> GetSemesterPerformance(const std::wstring& yr = L"", const std::wstring& course = L"", const std::wstring& yrLvl = L"") const;
		std::vector<CategoryAverage> GetSubjectPerformance(const std::wstring& yr = L"", const std::wstring& sem = L"", const std::wstring& course = L"", const std::wstring& yrLvl = L"") const;
		std::vector<StudentTermPerformance> GetStudentTermHistory(const std::wstring& studentId) const;

		// Phase 6: Attendance Management
		bool AddAttendance(const AttendanceRecord& record, std::wstring& error);
		bool UpdateAttendance(const AttendanceRecord& record, std::wstring& error);
		bool DeleteAttendance(int64_t attendanceId, std::wstring& error);
		bool AttendanceExists(const std::wstring& studentId, const std::wstring& date, int64_t excludeId = 0) const;
		std::vector<AttendanceRecord> GetAttendance(
			const std::wstring& studentId  = L"",
			const std::wstring& date       = L"",
			const std::wstring& course     = L"",
			const std::wstring& yearLevel  = L"",
			const std::wstring& status     = L"",
			const std::wstring& search     = L"") const;
		const AttendanceRecord* FindAttendanceById(int64_t attendanceId) const;
		AttendanceSummary GetAttendanceSummary(const std::wstring& studentId,
			const std::wstring& dateFrom = L"", const std::wstring& dateTo = L"") const;

		// Phase 12: Teacher Management, Assignments, and Requests
		std::vector<TeacherProfileRecord> LoadAllTeachers() const;
		const TeacherProfileRecord* FindTeacherById(const std::wstring& teacherId) const;
		bool AddOrUpdateTeacher(const TeacherProfileRecord& teacher, std::wstring& error);
		bool DeleteTeacher(const std::wstring& teacherId, std::wstring& error);

		std::vector<TeacherAssignmentRecord> GetTeacherAssignments(const std::wstring& teacherId) const;
		bool AddTeacherAssignment(TeacherAssignmentRecord& assignment, std::wstring& error);
		bool UpdateTeacherAssignment(const TeacherAssignmentRecord& assignment, std::wstring& error);
		bool DeleteTeacherAssignment(int64_t assignmentId, std::wstring& error);
		bool IsTeacherAssigned(const std::wstring& teacherId, const std::wstring& subjectCode, const std::wstring& section) const;

		std::vector<TeacherRequestRecord> GetTeacherRequests(const std::wstring& teacherId = L"", const std::wstring& status = L"") const;
		const TeacherRequestRecord* FindRequestById(int64_t requestId) const;
		bool AddTeacherRequest(TeacherRequestRecord& request, std::wstring& error);
		bool ReviewTeacherRequest(int64_t requestId, bool approve, const std::wstring& adminId, const std::wstring& remarks, std::wstring& error);

		// Phase 13: shared service data layer. Student calls are scoped to the
		// authenticated account's linkedStudentId; document reviews require Admin/Registrar.
		bool AddDocumentRequest(DocumentRequestRecord& request, const Account& actor, std::wstring& error);
		bool UpdateDocumentRequest(const DocumentRequestRecord& request, const Account& actor, std::wstring& error);
		std::vector<DocumentRequestRecord> GetDocumentRequests(const Account& actor, std::wstring& error) const;
		const DocumentRequestRecord* FindDocumentRequest(const std::wstring& requestId, const Account& actor, std::wstring& error) const;

		bool AddLostFoundItem(LostFoundRecord& item, const Account& actor, std::wstring& error);
		bool UpdateLostFoundItem(const LostFoundRecord& item, const Account& actor, std::wstring& error);
		std::vector<LostFoundRecord> GetLostFoundItems(const Account& actor, std::wstring& error) const;
		const LostFoundRecord* FindLostFoundItem(const std::wstring& itemId, const Account& actor, std::wstring& error) const;

		bool AddLostFoundClaim(LostFoundClaimRecord& claim, const Account& actor, std::wstring& error);
		bool UpdateLostFoundClaim(const LostFoundClaimRecord& claim, const Account& actor, std::wstring& error);
		std::vector<LostFoundClaimRecord> GetLostFoundClaims(const Account& actor, std::wstring& error) const;

	private:
		bool CreateSchema(std::wstring& error);
		bool EqualCI(const std::wstring& a, const std::wstring& b) const;
		std::wstring dbPath_;
	};

	bool HashPassword(const std::wstring& password, std::wstring& salt, std::wstring& hash, std::wstring& error);
	bool VerifyPassword(const std::wstring& password, const std::wstring& salt, const std::wstring& expectedHash);
	std::wstring NewId();
	std::wstring CurrentUtc();
	std::wstring CurrentDateIso();
	std::wstring ToLower(std::wstring value);
	bool IsValidUsername(const std::wstring& username);
	bool IsValidPassword(const std::wstring& password);
	bool IsValidEmail(const std::wstring& email);
	bool IsValidDate(const std::wstring& date);

	enum ControlId : int
	{
		IDC_LOGIN_USERNAME = 1001,
		IDC_LOGIN_PASSWORD,
		IDC_LOGIN_REMEMBER,
		IDC_LOGIN_BUTTON,
		IDC_LOGIN_REGISTER,
		IDC_LOGIN_FORGOT,
		IDC_SETUP_BUTTON,
		IDC_REG_STUDENT_ID,
		IDC_REG_FULL_NAME,
		IDC_REG_USERNAME,
		IDC_REG_PASSWORD,
		IDC_REG_CONFIRM,
		IDC_REG_BROWSE,
		IDC_REG_PREVIEW,
		IDC_REG_REMOVE,
		IDC_REG_SUBMIT,
		IDC_REG_BACK,
		IDC_SETUP_STUDENT_ID,
		IDC_SETUP_FULL_NAME,
		IDC_SETUP_ADMIN_USER,
		IDC_SETUP_ADMIN_PASSWORD,
		IDC_SETUP_ADMIN_CONFIRM,
		IDC_SETUP_SUBMIT,
		IDC_SETUP_BACK,
		IDC_DASH_LOGOUT,
		IDC_DASH_PROFILE,
		IDC_DASH_PROFILE_PREVIEW,
		IDC_DASH_PROFILE_BROWSE,
		IDC_DASH_PROFILE_REMOVE,
		IDC_NAV_DASHBOARD,
		IDC_DASH_STUDENT_RECORDS,
		IDC_NAV_GRADES,
		IDC_NAV_ATTENDANCE,
		IDC_NAV_REPORTS,
		IDC_NAV_DIGITAL_ID,
		IDC_DASH_USER_INFO,
		IDC_DASH_STAT_TOTAL,
		IDC_DASH_STAT_ACTIVE,
		IDC_RECORDS_BACK,
		IDC_RECORDS_ADD,
		IDC_RECORDS_SEARCH,
		IDC_RECORDS_PROGRAM_FILTER,
		IDC_RECORDS_YEAR_FILTER,
		IDC_RECORDS_STATUS_FILTER,
		IDC_RECORDS_CLEAR_FILTERS,
		IDC_RECORDS_TABLE,
		IDC_RECORDS_EDIT,
		IDC_RECORDS_DELETE,
		IDC_RECORDS_COUNT_LABEL,
		IDC_RECORDS_EMPTY_LABEL,
		IDC_RECORDS_SEARCH_BTN,
		IDC_RECORDS_CLEAR_SEARCH,
		IDC_RECORDS_RESET_FILTERS,
		IDC_FORM_TITLE,
		IDC_FORM_SUBTITLE,
		IDC_FORM_BACK,
		IDC_FORM_SAVE,
		IDC_FORM_STUDENT_ID,
		IDC_FORM_GEN_ID,
		IDC_FORM_FIRST_NAME,
		IDC_FORM_MIDDLE_NAME,
		IDC_FORM_LAST_NAME,
		IDC_FORM_GENDER,
		IDC_FORM_DOB,
		IDC_FORM_EMAIL,
		IDC_FORM_CONTACT,
		IDC_FORM_ADDRESS,
		IDC_FORM_PROGRAM,
		IDC_FORM_YEAR,
		IDC_FORM_SECTION,
		IDC_FORM_STATUS,
		IDC_FORM_ENROLLMENT,
		IDC_FORM_PICTURE,
		IDC_FORM_BROWSE,
		IDC_FORM_REMOVE,
		IDC_FORM_PICTURE_NAME,
		IDC_FORM_MESSAGE,
		IDC_FORM_SAVE_BOTTOM,
		IDC_FORM_CANCEL_BOTTOM,

		// Phase 4: Grade Management Controls (Admin)
		IDC_GRADES_STUDENT_COMBO = 2001,
		IDC_GRADES_SEM_FILTER,
		IDC_GRADES_YEAR_FILTER,
		IDC_GRADES_CLEAR_FILTERS,
		IDC_GRADES_ADD_BTN,
		IDC_GRADES_EDIT_BTN,
		IDC_GRADES_DELETE_BTN,
		IDC_GRADES_TABLE,
		IDC_GRADES_EMPTY_LABEL,
		IDC_GRADES_GWA_SEM_VAL,
		IDC_GRADES_GWA_YEAR_VAL,
		IDC_GRADES_GWA_CUM_VAL,
		IDC_GRADES_TOTAL_UNITS_VAL,
		IDC_GRADES_STUDENT_INFO,

		// Grade Entry Form Controls
		IDC_GRADEFORM_TITLE = 2101,
		IDC_GRADEFORM_SUBTITLE,
		IDC_GRADEFORM_STUDENT_ID,
		IDC_GRADEFORM_STUDENT_NAME,
		IDC_GRADEFORM_SUBJ_CODE,
		IDC_GRADEFORM_SUBJ_NAME,
		IDC_GRADEFORM_UNITS,
		IDC_GRADEFORM_GRADE,
		IDC_GRADEFORM_SEMESTER,
		IDC_GRADEFORM_YEAR,
		IDC_GRADEFORM_SAVE,
		IDC_GRADEFORM_CANCEL,
		IDC_GRADEFORM_MESSAGE,
		IDC_GRADEFORM_SAVE_BOTTOM,
		IDC_GRADEFORM_CANCEL_BOTTOM,

		// Student View Grade Controls
		IDC_STUGRADES_SEM_FILTER = 2201,
		IDC_STUGRADES_YEAR_FILTER,
		IDC_STUGRADES_CLEAR_FILTERS,
		IDC_STUGRADES_TABLE,
		IDC_STUGRADES_EMPTY_LABEL,
		IDC_STUGRADES_GWA_SEM,
		IDC_STUGRADES_GWA_YEAR,
		IDC_STUGRADES_GWA_CUM,
		IDC_STUGRADES_UNITS,
		IDC_STUGRADES_STATUS,

		// Phase 5: Navigation & Academic Performance Analytics Controls
		IDC_NAV_ANALYTICS = 2301,
		IDC_ANALYTICS_YEAR_FILTER = 3001,
		IDC_ANALYTICS_SEM_FILTER,
		IDC_ANALYTICS_COURSE_FILTER,
		IDC_ANALYTICS_LEVEL_FILTER,
		IDC_ANALYTICS_RESET_FILTERS,
		IDC_ANALYTICS_STUDENT_COMBO,
		IDC_ANALYTICS_VIEW_STUDENT_BTN,
		IDC_ANALYTICS_STAT_GRADED_COUNT,
		IDC_ANALYTICS_STAT_AVG_GWA,
		IDC_ANALYTICS_STAT_COMPLETE_COUNT,
		IDC_ANALYTICS_STAT_INCOMPLETE_COUNT,
		IDC_ANALYTICS_EMPTY_LABEL,
		IDC_ANALYTICS_SUBJECT_LIST,
		IDC_ANALYTICS_HISTORY_LIST,

		// Phase 6: Attendance Monitoring Controls
		IDC_NAV_ATTENDANCE_ADMIN = 4001,  // admin-only attendance nav
		IDC_ATTEND_SEARCH        = 4010,
		IDC_ATTEND_SEARCH_BTN,
		IDC_ATTEND_CLEAR_SEARCH,
		IDC_ATTEND_DATE_FILTER,
		IDC_ATTEND_COURSE_FILTER,
		IDC_ATTEND_YEAR_FILTER,
		IDC_ATTEND_STATUS_FILTER,
		IDC_ATTEND_RESET_FILTERS,
		IDC_ATTEND_TABLE,
		IDC_ATTEND_ADD_BTN,
		IDC_ATTEND_EDIT_BTN,
		IDC_ATTEND_DELETE_BTN,
		IDC_ATTEND_EMPTY_LABEL,
		IDC_ATTEND_STAT_TOTAL,
		IDC_ATTEND_STAT_PRESENT,
		IDC_ATTEND_STAT_LATE,
		IDC_ATTEND_STAT_ABSENT,
		IDC_ATTEND_STAT_RATE,

		// Attendance Form Controls
		IDC_ATTENDFORM_TITLE     = 4101,
		IDC_ATTENDFORM_SUBTITLE,
		IDC_ATTENDFORM_STUDENT_COMBO,
		IDC_ATTENDFORM_STUDENT_NAME,
		IDC_ATTENDFORM_COURSE,
		IDC_ATTENDFORM_YEAR,
		IDC_ATTENDFORM_SECTION,
		IDC_ATTENDFORM_DATE,
		IDC_ATTENDFORM_TIMEIN,
		IDC_ATTENDFORM_TIMEOUT,
		IDC_ATTENDFORM_STATUS,
		IDC_ATTENDFORM_REMARKS,
		IDC_ATTENDFORM_SAVE,
		IDC_ATTENDFORM_CANCEL,
		IDC_ATTENDFORM_MESSAGE,

		// Student Attendance View Controls
		IDC_STUATTEND_TABLE      = 4201,
		IDC_STUATTEND_DATE_FILTER,
		IDC_STUATTEND_CLEAR,
		IDC_STUATTEND_EMPTY_LABEL,
		IDC_STUATTEND_STAT_PRESENT,
		IDC_STUATTEND_STAT_LATE,
		IDC_STUATTEND_STAT_ABSENT,
		IDC_STUATTEND_STAT_EXCUSED,
		IDC_STUATTEND_STAT_PCT,

		// Phase 7: Academic Ranking Controls
		IDC_NAV_RANKING = 5001,

		// Admin Ranking Controls
		IDC_RANKING_SEARCH = 5010,
		IDC_RANKING_SEARCH_BTN,
		IDC_RANKING_CLEAR_SEARCH,
		IDC_RANKING_COURSE_FILTER,
		IDC_RANKING_YEAR_FILTER,
		IDC_RANKING_SEM_FILTER,
		IDC_RANKING_ACADYEAR_FILTER,
		IDC_RANKING_SORT_ORDER,
		IDC_RANKING_CLEAR_FILTERS,
		IDC_RANKING_TABLE,
		IDC_RANKING_EMPTY_LABEL,
		IDC_RANKING_STAT_TOTAL,
		IDC_RANKING_STAT_TOP_GWA,
		IDC_RANKING_STAT_AVG_GWA,

		// Student Ranking Controls
		IDC_STURANK_TABLE = 5201,
		IDC_STURANK_SEM_FILTER,
		IDC_STURANK_ACADYEAR_FILTER,
		IDC_STURANK_CLEAR_FILTERS,
		IDC_STURANK_STAT_RANK,
		IDC_STURANK_STAT_GWA,
		IDC_STURANK_STAT_STANDING,
		IDC_STURANK_EMPTY_LABEL,

		// Phase 8: Digital Report Card Controls
		IDC_RC_SEARCH = 7010,
		IDC_RC_SEARCH_BTN,
		IDC_RC_CLEAR_SEARCH,
		IDC_RC_COURSE_FILTER,
		IDC_RC_YEAR_FILTER,
		IDC_RC_SEM_FILTER,
		IDC_RC_ACADYEAR_FILTER,
		IDC_RC_CLEAR_FILTERS,
		IDC_RC_TABLE,
		IDC_RC_PREVIEW_BTN,
		IDC_RC_GENERATE_PDF_BTN,
		IDC_RC_OPEN_PDF_BTN,
		IDC_RC_EMPTY_LABEL,
		IDC_RC_STAT_TOTAL,
		IDC_RC_STAT_GENERATED,

		// Student Report Card Controls
		IDC_SRC_SEM_FILTER = 7101,
		IDC_SRC_ACADYEAR_FILTER,
		IDC_SRC_CLEAR_FILTERS,
		IDC_SRC_GENERATE_PDF_BTN,
		IDC_SRC_OPEN_PDF_BTN,
		IDC_SRC_TABLE,
		IDC_SRC_EMPTY_LABEL,
		IDC_SRC_STAT_GWA,
		IDC_SRC_STAT_RANK,
		IDC_SRC_STAT_STATUS,

		// Phase 9: Digital Student ID controls
		IDC_ID_SEARCH = 8001,
		IDC_ID_COURSE_FILTER,
		IDC_ID_YEAR_FILTER,
		IDC_ID_SECTION_FILTER,
		IDC_ID_TABLE,
		IDC_ID_PREVIEW,
		IDC_ID_GENERATE,
		IDC_ID_STATUS_TOGGLE,
		IDC_ID_SAVE,
		IDC_ID_OPEN,
		IDC_ID_VERIFY_INPUT,
		IDC_ID_VERIFY_BUTTON,
		IDC_ID_STATUS_LABEL,
		IDC_MY_ID_PREVIEW,
		IDC_MY_ID_SAVE,
		IDC_MY_ID_PRINT,
		IDC_MY_ID_STATUS,

		// Phase 12: Teacher & Approval Workflow Controls
		IDC_NAV_TEACHER_DASHBOARD = 9101,
		IDC_NAV_TEACHER_MANAGEMENT,
		IDC_NAV_APPROVAL_REQUESTS,
		IDC_TEACHER_NAV_DASHBOARD,
		IDC_TEACHER_NAV_ASSIGNED,
		IDC_TEACHER_NAV_REQUESTS,
		IDC_TEACHER_NAV_HISTORY,
		IDC_TEACHER_NAV_PROFILE,
		IDC_TEACHER_NAV_CHANGE_PASS,
		IDC_TEACHER_NAV_LOGOUT,
		IDC_TEACHER_CHANGEPASS_CURRENT,
		IDC_TEACHER_CHANGEPASS_NEW,
		IDC_TEACHER_CHANGEPASS_CONFIRM,
		IDC_TEACHER_CHANGEPASS_SAVE,
		IDC_TEACHER_CHANGEPASS_CANCEL,
		IDC_TEACHER_PROF_CHANGEPASS_BTN,
		IDC_TEACHER_PROF_BACK_BTN,
		IDC_TEACHER_REQ_SUBJ_COMBO,
		IDC_TEACHER_REQ_STU_COMBO,
		IDC_TEACHER_REQ_PROPOSED_EDIT,
		IDC_TEACHER_REQ_REASON_EDIT,
		IDC_TEACHER_REQ_OPEN_SUBJ_BTN,
		IDC_TEACHER_HIST_FILTER,
		IDC_TEACHER_HIST_TABLE,
		IDC_TEACHER_ASSIGN_ADD_AY,
		IDC_TEACHER_ASSIGN_ADD_SEM,
		IDC_TEACHER_ASSIGN_EDIT_BTN,
		IDC_LOGIN_TOGGLE_PASS,
		IDC_TEACHER_SEARCH_EDIT,
		IDC_TEACHER_MANAGE_GRADES_BTN,
		IDC_TEACHER_MANAGE_SUBJ_BTN,
		IDC_TEACHER_STUDENTS_BACK_BTN,
		IDC_TEACHER_STUDENTS_TABLE,
		IDC_TEACHER_STUDENT_PROPOSED_GRADE,
		IDC_TEACHER_STUDENT_REASON,
		IDC_TEACHER_STUDENT_SUBMIT_REQ,
		IDC_TEACHER_LIST_TABLE,
		IDC_TEACHER_ADD_BTN,
		IDC_TEACHER_EDIT_BTN,
		IDC_TEACHER_STATUS_TOGGLE,
		IDC_TEACHER_ASSIGN_BTN,
		IDC_TEACHER_ASSIGN_TABLE,
		IDC_TEACHER_REQ_TABLE,
		IDC_TEACHER_SUBMIT_REQ_BTN,
		IDC_TEACHER_REQ_TYPE,
		IDC_TEACHER_REQ_STUDENT,
		IDC_TEACHER_REQ_SUBJECT,
		IDC_TEACHER_REQ_PROP_VAL,
		IDC_TEACHER_REQ_REASON,
		IDC_ADMIN_REQ_TABLE,
		IDC_ADMIN_REQ_FILTER_STATUS,
		IDC_ADMIN_REQ_SEARCH,
		IDC_ADMIN_REQ_APPROVE_BTN,
		IDC_ADMIN_REQ_REJECT_BTN,
		IDC_ADMIN_REQ_REMARKS,

		// Teacher Profile & Edit Form Controls
		IDC_TEACHER_VIEW_BTN,
		IDC_TEACHER_RESET_PASS_BTN,
		IDC_TEACHER_FORM_ID,
		IDC_TEACHER_FORM_EMP_ID,
		IDC_TEACHER_FORM_NAME,
		IDC_TEACHER_FORM_USERNAME,
		IDC_TEACHER_FORM_EMAIL,
		IDC_TEACHER_FORM_CONTACT,
		IDC_TEACHER_FORM_DEPT,
		IDC_TEACHER_FORM_SPEC,
		IDC_TEACHER_FORM_STATUS,
		IDC_TEACHER_FORM_SAVE_BTN,
		IDC_TEACHER_FORM_CANCEL_BTN,
		IDC_TEACHER_ASSIGN_ADD_SUBJ,
		IDC_TEACHER_ASSIGN_ADD_SEC,
		IDC_TEACHER_ASSIGN_ADD_BTN,
		IDC_TEACHER_ASSIGN_DEL_BTN,

		// Phase 10: Portfolio controls
		IDC_NAV_PORTFOLIO = 10001,
		IDC_PORTFOLIO_SEARCH,
		IDC_PORTFOLIO_STUDENTS,
		IDC_PORTFOLIO_ADMIN_GRADES,
		IDC_PORTFOLIO_ADMIN_ACHIEVEMENTS,
		IDC_PORTFOLIO_ACHIEVEMENT_ADD,
		IDC_PORTFOLIO_ACHIEVEMENT_EDIT,
		IDC_PORTFOLIO_ACHIEVEMENT_DELETE,
		IDC_PORTFOLIO_STUDENT_GRADES = 10101,
		IDC_PORTFOLIO_STUDENT_ACHIEVEMENTS,
		IDC_PORTFOLIO_ACHIEVEMENT_TITLE = 10201,
		IDC_PORTFOLIO_ACHIEVEMENT_DESCRIPTION,
		IDC_PORTFOLIO_ACHIEVEMENT_YEAR,
		IDC_PORTFOLIO_ACHIEVEMENT_SEMESTER,
		IDC_PORTFOLIO_ACHIEVEMENT_DATE,
		IDC_PORTFOLIO_ACHIEVEMENT_RECOGNITION,
		IDC_PORTFOLIO_ACHIEVEMENT_SAVE,
		IDC_PORTFOLIO_ACHIEVEMENT_CANCEL,

		// Phase 11: Activity Log controls
		IDC_NAV_ACTIVITY_LOGS = 11001,
		IDC_ACTIVITY_USER_SEARCH,
		IDC_ACTIVITY_ACTION_SEARCH,
		IDC_ACTIVITY_ROLE_FILTER,
		IDC_ACTIVITY_MODULE_FILTER,
		IDC_ACTIVITY_DATE_FROM,
		IDC_ACTIVITY_DATE_TO,
		IDC_ACTIVITY_SORT,
		IDC_ACTIVITY_APPLY,
		IDC_ACTIVITY_CLEAR,
		IDC_ACTIVITY_TABLE,
		IDC_ACTIVITY_EMPTY,
		IDC_ACTIVITY_DETAIL_ACCOUNT,
		IDC_ACTIVITY_DETAIL_ACTION,
		IDC_ACTIVITY_DETAIL_MODULE,
		IDC_ACTIVITY_DETAIL_TIME,
		IDC_ACTIVITY_DETAIL_TEXT,

		// Phase 14: Local Document Request Management
		IDC_NAV_DOCUMENT_REQUESTS = 13001,
		IDC_DOCREQ_TYPE,
		IDC_DOCREQ_PURPOSE,
		IDC_DOCREQ_SUBMIT,
		IDC_DOCREQ_TABLE,
		IDC_DOCREQ_STATUS,
		IDC_DOCREQ_REMARKS,
		IDC_DOCREQ_UPDATE,
		IDC_DOCREQ_SEARCH,
		IDC_DOCREQ_FILTER_TYPE,
		IDC_DOCREQ_FILTER_STATUS,
		IDC_DOCREQ_CLEAR_FILTERS,
		IDC_DOCREQ_DETAILS,
		IDC_DOCREQ_EMPTY,

		// Phase 15: Local Lost & Found
		IDC_NAV_LOST_FOUND = 15001,
		IDC_LF_TABLE,
		IDC_LF_SEARCH,
		IDC_LF_CATEGORY_FILTER,
		IDC_LF_TYPE_FILTER,
		IDC_LF_NAME,
		IDC_LF_CATEGORY,
		IDC_LF_TYPE,
		IDC_LF_LOCATION,
		IDC_LF_DATE,
		IDC_LF_DESCRIPTION,
		IDC_LF_PHOTO,
		IDC_LF_BROWSE,
		IDC_LF_SUBMIT,
		IDC_LF_CLAIM_DESC,
		IDC_LF_CLAIM,
		IDC_LF_STATUS,
		IDC_LF_REMARKS,
		IDC_LF_SAVE,
		IDC_LF_CLAIMS,
		IDC_LF_CLAIM_REMARKS,
		IDC_LF_APPROVE,
		IDC_LF_REJECT,
		IDC_LF_ARCHIVE,
		IDC_LF_OPEN_PHOTO,
		IDC_LF_STATUS_FILTER,

		// Phase 16: Admin Command Center controls
		IDC_DASH_ADMIN_REFRESH = 16001,
		IDC_DASH_ADMIN_TASKS,
		IDC_DASH_ADMIN_ACTIVITY,
		IDC_DASH_ADMIN_TASKS_EMPTY,
		IDC_DASH_ADMIN_ACTIVITY_EMPTY,
		IDC_DASH_ADMIN_GREETING,
		IDC_DASH_ADMIN_DATE,
		IDC_DASH_ADMIN_TOTAL_STUDENTS,
		IDC_DASH_ADMIN_TOTAL_TEACHERS,
		IDC_DASH_ADMIN_ACTIVE_STUDENTS,
		IDC_DASH_ADMIN_ENROLLMENTS,
		IDC_DASH_ADMIN_DOC_PENDING,
		IDC_DASH_ADMIN_DOC_PROCESSING,
		IDC_DASH_ADMIN_DOC_READY,
		IDC_DASH_ADMIN_FOUND_AVAILABLE,
		IDC_DASH_ADMIN_CLAIMS_PENDING,
		IDC_DASH_ADMIN_ITEMS_CLAIMED,
		IDC_DASH_ADMIN_ATTEND_PRESENT,
		IDC_DASH_ADMIN_ATTEND_ABSENT,
		IDC_DASH_ADMIN_ATTEND_LATE,
		IDC_DASH_ADMIN_TITLE = 16030,
		IDC_DASH_ADMIN_SECTION_STAFF,
		IDC_DASH_ADMIN_SECTION_SERVICES,
		IDC_DASH_ADMIN_SECTION_ATTENDANCE,
		IDC_DASH_ADMIN_SECTION_TASKS,
		IDC_DASH_ADMIN_SECTION_ACTIVITY,
		IDC_DASH_ADMIN_LABEL_TOTAL_STUDENTS = 16040,
		IDC_DASH_ADMIN_LABEL_TOTAL_TEACHERS,
		IDC_DASH_ADMIN_LABEL_ACTIVE_STUDENTS,
		IDC_DASH_ADMIN_LABEL_ENROLLMENTS,
		IDC_DASH_ADMIN_LABEL_DOC_PENDING,
		IDC_DASH_ADMIN_LABEL_DOC_PROCESSING,
		IDC_DASH_ADMIN_LABEL_DOC_READY,
		IDC_DASH_ADMIN_LABEL_FOUND_AVAILABLE,
		IDC_DASH_ADMIN_LABEL_CLAIMS_PENDING,
		IDC_DASH_ADMIN_LABEL_ITEMS_CLAIMED,
		IDC_DASH_ADMIN_LABEL_ATTEND_PRESENT,
		IDC_DASH_ADMIN_LABEL_ATTEND_ABSENT,
		IDC_DASH_ADMIN_LABEL_ATTEND_LATE,
	};

	class Application
	{
	public:
		explicit Application(HINSTANCE instance);
		int Run(int showCommand);

	private:
		HINSTANCE instance_ = nullptr;
		HWND window_ = nullptr;
		HWND pageLogin_ = nullptr;
		HWND pageRegister_ = nullptr;
		HWND pageSetup_ = nullptr;
		HWND pageDashboard_ = nullptr;
		HWND activePage_ = nullptr;
		HWND pageRecords_ = nullptr;
		HWND pageStudentForm_ = nullptr;
		HWND pageSidebar_ = nullptr;
		HWND dashboardContent_ = nullptr;
		HFONT regularFont_ = nullptr;
		HFONT mediumFont_ = nullptr;
		HFONT titleFont_ = nullptr;
		HFONT headerFont_ = nullptr;
		HBRUSH navyBrush_ = nullptr;
		HBRUSH backgroundBrush_ = nullptr;
		HBRUSH cardBrush_ = nullptr;
		HBRUSH teacherDarkNavyBrush_ = nullptr;
		HBRUSH teacherCardBrush_ = nullptr;
		ULONG_PTR gdiplusToken_ = 0;
		bool comInitialized_ = false;
		AccountStore store_;
		Account currentAccount_;
		bool hasCurrentAccount_ = false;
		bool rememberMe_ = false;
		std::wstring rememberUsername_;
		std::wstring selectedPicturePath_;
		Gdiplus::Image* previewImage_ = nullptr;
		HBITMAP previewBitmap_ = nullptr;
		HBITMAP formPictureBitmap_ = nullptr;
		Gdiplus::Image* formPictureImage_ = nullptr;
		Gdiplus::Image* loginSchoolPhoto_ = nullptr;
		Gdiplus::Image* loginSchoolLogo_ = nullptr;
		std::wstring formPicturePath_;
		std::wstring editingStudentId_;
		bool formIsEdit_ = false;
		HWND recordsTable_ = nullptr;
		HWND recordsEmptyLabel_ = nullptr;
		HWND recordsCountLabel_ = nullptr;

		// Phase 4: Grade Management fields
		HWND pageGrades_ = nullptr;
		HWND pageGradeForm_ = nullptr;
		HWND pageStudentGrades_ = nullptr;
		HWND gradesTable_ = nullptr;
		HWND gradesEmptyLabel_ = nullptr;
		HWND gradesStudentCombo_ = nullptr;
		HWND gradesSemCombo_ = nullptr;
		HWND gradesYearCombo_ = nullptr;
		HWND gradesGwaSemLabel_ = nullptr;
		HWND gradesGwaYearLabel_ = nullptr;
		HWND gradesGwaCumLabel_ = nullptr;
		HWND gradesTotalUnitsLabel_ = nullptr;
		HWND gradesStudentInfoLabel_ = nullptr;
		HWND studentGradesTable_ = nullptr;
		HWND studentGradesEmptyLabel_ = nullptr;
		HWND stuGradesSemCombo_ = nullptr;
		HWND stuGradesYearCombo_ = nullptr;
		HWND stuGradesGwaSemLabel_ = nullptr;
		HWND stuGradesGwaYearLabel_ = nullptr;
		HWND stuGradesGwaCumLabel_ = nullptr;
		HWND stuGradesUnitsLabel_ = nullptr;
		std::wstring selectedGradeStudentId_;
		int64_t editingGradeId_ = 0;
		bool gradeFormIsEdit_ = false;

		// Phase 5: Academic Analytics fields
		HWND pageAnalytics_ = nullptr;
		HWND analyticsYearCombo_ = nullptr;
		HWND analyticsSemCombo_ = nullptr;
		HWND analyticsCourseCombo_ = nullptr;
		HWND analyticsLevelCombo_ = nullptr;
		HWND analyticsStudentCombo_ = nullptr;
		HWND analyticsStatGradedLabel_ = nullptr;
		HWND analyticsStatAvgGwaLabel_ = nullptr;
		HWND analyticsStatCompleteLabel_ = nullptr;
		HWND analyticsStatIncompleteLabel_ = nullptr;
		HWND analyticsEmptyLabel_ = nullptr;
		HWND analyticsSubjectList_ = nullptr;
		HWND analyticsHistoryList_ = nullptr;

		// Phase 6: Attendance Monitoring fields
		HWND pageAttendance_    = nullptr;
		HWND pageAttendForm_    = nullptr;
		HWND pageStudentAttend_ = nullptr;
		HWND attendTable_       = nullptr;
		HWND attendEmptyLabel_  = nullptr;
		HWND attendSearchEdit_  = nullptr;
		HWND attendDateFilter_  = nullptr;
		HWND attendCourseFilter_= nullptr;
		HWND attendYearFilter_  = nullptr;
		HWND attendStatusFilter_= nullptr;
		HWND attendStatTotal_   = nullptr;
		HWND attendStatPresent_ = nullptr;
		HWND attendStatLate_    = nullptr;
		HWND attendStatAbsent_  = nullptr;
		HWND attendStatRate_    = nullptr;
		HWND stuAttendTable_    = nullptr;
		HWND stuAttendEmpty_    = nullptr;
		HWND stuAttendDateFilter_ = nullptr;
		HWND stuAttendPctLabel_ = nullptr;
		HWND stuAttendPresent_  = nullptr;
		HWND stuAttendLate_     = nullptr;
		HWND stuAttendAbsent_   = nullptr;
		HWND stuAttendExcused_  = nullptr;
		int64_t editingAttendId_ = 0;
		bool attendFormIsEdit_   = false;

		// Phase 7: Academic Ranking fields
		HWND pageRanking_        = nullptr;
		HWND pageStudentRanking_ = nullptr;
		HWND rankingTable_       = nullptr;
		HWND rankingEmptyLabel_  = nullptr;
		HWND rankingSearchEdit_  = nullptr;
		HWND rankingCourseFilter_= nullptr;
		HWND rankingYearFilter_  = nullptr;
		HWND rankingSemFilter_   = nullptr;
		HWND rankingAcadYearFilter_ = nullptr;
		HWND rankingSortOrder_   = nullptr;
		HWND rankingStatTotal_   = nullptr;
		HWND rankingStatTopGwa_  = nullptr;
		HWND rankingStatAvgGwa_  = nullptr;
		HWND stuRankTable_       = nullptr;
		HWND stuRankEmpty_       = nullptr;
		HWND stuRankSemFilter_   = nullptr;
		HWND stuRankAcadYearFilter_ = nullptr;
		HWND stuRankStatRank_    = nullptr;
		HWND stuRankStatGwa_     = nullptr;
		HWND stuRankStatStanding_ = nullptr;

		// Phase 8: Digital Report Card fields
		HWND pageReportCard_     = nullptr;
		HWND pageStudentReportCard_ = nullptr;
		HWND pageDigitalId_ = nullptr;
		HWND pageMyDigitalId_ = nullptr;
		HWND pageAdminPortfolio_ = nullptr;
		HWND pageStudentPortfolio_ = nullptr;
		HWND pageAchievementForm_ = nullptr;
		HWND pageActivityLogs_ = nullptr;
		HWND pageDocumentRequests_ = nullptr;
		HWND pageLostFound_ = nullptr;
		HWND rcTable_            = nullptr;
		HWND rcEmptyLabel_       = nullptr;
		HWND rcSearchEdit_       = nullptr;
		HWND rcCourseFilter_     = nullptr;
		HWND rcYearFilter_       = nullptr;
		HWND rcSemFilter_        = nullptr;
		HWND rcAcadYearFilter_   = nullptr;
		HWND rcStatTotal_        = nullptr;
		HWND rcStatGenerated_    = nullptr;
		std::wstring rcSelectedStudentId_;
		HWND rcPreviewPanel_     = nullptr;
		HWND rcPreviewClose_     = nullptr;
		int rcPreviewScrollPos_ = 0;
		int rcPreviewContentHeight_ = 0;
		HWND rcGradesTable_      = nullptr;
		HWND srcTable_           = nullptr;
		HWND srcEmpty_           = nullptr;
		HWND srcSemFilter_       = nullptr;
		HWND srcAcadYearFilter_  = nullptr;
		HWND srcStatGwa_         = nullptr;
		HWND srcStatRank_        = nullptr;
		HWND srcStatStatus_      = nullptr;
		std::wstring lastPdfPath_;
		HWND digitalIdTable_ = nullptr;
		HWND digitalIdPreviewControl_ = nullptr;
		HWND myDigitalIdPreviewControl_ = nullptr;
		HWND digitalIdStatusLabel_ = nullptr;
		HWND myDigitalIdStatusLabel_ = nullptr;
		std::wstring digitalIdSelectedStudentId_;
		std::wstring digitalIdLastImagePath_;
		HBITMAP digitalIdPreviewBitmap_ = nullptr;
		HBITMAP myDigitalIdPreviewBitmap_ = nullptr;
		HWND portfolioStudentsTable_ = nullptr;
		HWND portfolioSearchEdit_ = nullptr;
		PortfolioViewControls adminPortfolioView_;
		PortfolioViewControls studentPortfolioView_;
		std::wstring portfolioSelectedStudentId_;
		int64_t editingAchievementId_ = 0;
		HWND activityLogsTable_ = nullptr;
		HWND activityLogsEmpty_ = nullptr;
		HWND activityUserSearch_ = nullptr;
		HWND activityActionSearch_ = nullptr;
		HWND activityRoleFilter_ = nullptr;
		HWND activityModuleFilter_ = nullptr;
		HWND activityDateFrom_ = nullptr;
		HWND activityDateTo_ = nullptr;
		HWND activitySort_ = nullptr;
		HWND activityDetailAccount_ = nullptr;
		HWND activityDetailAction_ = nullptr;
		HWND activityDetailModule_ = nullptr;
		HWND activityDetailTime_ = nullptr;
		HWND activityDetailText_ = nullptr;
		std::vector<ActivityLogRecord> activityLogRows_;
		HWND documentRequestTable_ = nullptr;
		HWND documentRequestType_ = nullptr;
		HWND documentRequestPurpose_ = nullptr;
		HWND documentRequestStatus_ = nullptr;
		HWND documentRequestRemarks_ = nullptr;
		HWND documentRequestSearch_ = nullptr;
		HWND documentRequestTypeFilter_ = nullptr;
		HWND documentRequestStatusFilter_ = nullptr;
		HWND documentRequestDetails_ = nullptr;
		HWND documentRequestEmpty_ = nullptr;
		std::vector<DocumentRequestRecord> documentRequestRows_;
		HWND lostFoundTable_ = nullptr, lostFoundClaimsTable_ = nullptr;
		HWND lostFoundSearch_ = nullptr, lostFoundCategoryFilter_ = nullptr, lostFoundTypeFilter_ = nullptr, lostFoundStatusFilter_ = nullptr;
		HWND lostFoundName_ = nullptr, lostFoundCategory_ = nullptr, lostFoundType_ = nullptr, lostFoundLocation_ = nullptr;
		HWND lostFoundDate_ = nullptr, lostFoundDescription_ = nullptr, lostFoundPhoto_ = nullptr;
		HWND lostFoundClaimDescription_ = nullptr, lostFoundStatus_ = nullptr, lostFoundRemarks_ = nullptr, lostFoundClaimRemarks_ = nullptr;
		std::vector<LostFoundRecord> lostFoundRows_;
		std::vector<LostFoundClaimRecord> lostFoundClaimRows_;
		struct DashboardTask
		{
			std::wstring type;
			std::wstring recordId;
			std::wstring relatedItemId;
			std::wstring name;
			std::wstring status;
			std::wstring submittedAt;
		};
		HWND dashboardAdminTasks_ = nullptr;
		HWND dashboardAdminActivity_ = nullptr;
		HWND dashboardAdminTasksEmpty_ = nullptr;
		HWND dashboardAdminActivityEmpty_ = nullptr;
		std::vector<DashboardTask> dashboardAdminTaskRows_;
		std::vector<ActivityLogRecord> dashboardAdminActivityRows_;

		// Phase 12: Teacher & Approval Workflow pages and controls
		HWND pageTeacherDashboard_ = nullptr;
		HWND pageTeacherManagement_ = nullptr;
		HWND pageTeacherForm_ = nullptr;
		HWND pageAdminApproval_ = nullptr;
		HWND teacherListTable_ = nullptr;
		HWND teacherAssignTable_ = nullptr;
		HWND teacherReqTable_ = nullptr;
		HWND adminReqTable_ = nullptr;
		HWND teacherFormAssignTable_ = nullptr;
		std::wstring selectedTeacherId_;
		bool teacherFormIsEdit_ = false;

		// Modern Teacher Dashboard & Enrolled Students controls
		HWND pageTeacherStudents_ = nullptr;
		HWND pageTeacherChangePass_ = nullptr;
		HWND pageTeacherProfile_ = nullptr;
		HWND pageTeacherRequests_ = nullptr;
		HWND pageTeacherHistory_ = nullptr;
		HWND teacherHistoryTable_ = nullptr;
		HWND teacherReqPendingTable_ = nullptr;
		bool loginPasswordVisible_ = false;
		HWND teacherSearchEdit_ = nullptr;
		HWND teacherDetailName_ = nullptr;
		HWND teacherDetailCode_ = nullptr;
		HWND teacherDetailSection_ = nullptr;
		HWND teacherDetailSem_ = nullptr;
		HWND teacherDetailAY_ = nullptr;
		HWND teacherDetailStudents_ = nullptr;
		HWND teacherManageGradesBtn_ = nullptr;
		HWND teacherStudentsTable_ = nullptr;
		HWND teacherGradeTargetStudent_ = nullptr;
		HWND teacherGradeCurrentVal_ = nullptr;
		HWND teacherGradeProposedEdit_ = nullptr;
		HWND teacherGradeReasonEdit_ = nullptr;
		HWND teacherGradeMsgLabel_ = nullptr;
		TeacherAssignmentRecord teacherActiveAssignment_;
		std::wstring teacherSelectedStudentId_;
		std::vector<TeacherAssignmentRecord> teacherCurrentAssignments_;

		// Responsive layout members
		int designWidth_  = 1220;
		int designHeight_ = 720;
		int currentWidth_  = 1220;
		int currentHeight_ = 720;
		double scaleX_ = 1.0;
		double contentScaleX_ = 1.0;
		double scaleY_ = 1.0;
		bool originalRectsRecorded_ = false;
		std::map<HWND, RECT> originalRects_;

		// Responsive layout helpers
		void RecordOriginalRects(HWND parent);
		void ScalePageControls(HWND page, double scaleX, double scaleY);
		void ApplyResponsiveLayout(int newWidth, int newHeight);

		// Phase 3: text-file student database
		StudentDatabase db_;

		static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
		LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
		bool Initialize();
		void CreateFonts();
		void CreatePages();
		void ShowPage(HWND page);
		void ShowLoginPage();
		void ShowRegistrationPage();
		void ShowSetupPage();
		void ShowDashboard(const Account& account);
		void BuildSidebar(HWND parent);
		void BuildLoginPage(HWND parent);
		void BuildRegistrationPage(HWND parent);
		void BuildSetupPage(HWND parent);
		void BuildDashboardPage(HWND parent);
		void BuildStudentRecordsPage(HWND parent);
		void BuildStudentFormPage(HWND parent);
		void ShowStudentRecordsPage();
		void ShowStudentForm(const StudentRecord* student);
		void RefreshStudentTable();
		void ClearStudentForm();
		bool ReadStudentForm(StudentRecord& student, std::wstring& error) const;
		void PopulateStudentForm(const StudentRecord& student);
		void ChooseStudentPicture();
		void ClearStudentPicture();
		void SetFormMessage(const std::wstring& message, bool error);
		void AutoGenerateStudentId();
		void UpdateDashboardStats();
		void BuildAdminCommandCenter(HWND parent);
		void RefreshAdminCommandCenter();
		void OpenSelectedAdminTask();
		void OpenSelectedDashboardActivity();

		// Phase 4: Grade Management methods
		void BuildAdminGradesPage(HWND parent);
		void BuildGradeFormPage(HWND parent);
		void BuildStudentGradesPage(HWND parent);
		void ShowAdminGradesPage();
		void ShowGradeForm(const GradeRecord* grade);
		void ShowStudentGradesPage();
		void RefreshAdminGradesTable();
		void RefreshStudentGradesTable();
		void PopulateStudentSelector();
		bool ReadGradeForm(GradeRecord& record, std::wstring& error) const;
		void PopulateGradeForm(const GradeRecord& record);
		void ClearGradeForm();
		void SetGradeFormMessage(const std::wstring& message, bool error);
		void HandleGradeSave();
		void HandleGradeDelete();

		// Phase 5: Academic Analytics methods
		void BuildAcademicAnalyticsPage(HWND parent);
		void ShowAcademicAnalyticsPage();
		void RefreshAnalyticsDashboard();
		void ShowStudentAnalyticsDetail(const std::wstring& studentId);
		void DrawAnalyticsCharts(HDC hdc);
		void PaintPage(HWND page, HDC hdc);
		void HandleCommand(int controlId, int notificationCode, HWND control);

		// Phase 6: Attendance Monitoring methods
		void BuildAdminAttendancePage(HWND parent);
		void BuildAttendanceFormPage(HWND parent);
		void BuildStudentAttendancePage(HWND parent);
		void ShowAdminAttendancePage();
		void ShowAttendanceForm(const AttendanceRecord* record);
		void ShowStudentAttendancePage();
		void RefreshAttendanceTable();
		void RefreshStudentAttendanceTable();
		void RefreshAttendanceSummaryCards();
		bool ReadAttendanceForm(AttendanceRecord& record, std::wstring& error) const;
		void PopulateAttendanceForm(const AttendanceRecord& record);
		void ClearAttendanceForm();
		void SetAttendanceFormMessage(const std::wstring& message, bool isError);
		void HandleAttendanceSave();
		void HandleAttendanceDelete();

		// Phase 7: Academic Ranking methods
		void BuildAdminRankingPage(HWND parent);
		void BuildStudentRankingPage(HWND parent);
		void ShowAdminRankingPage();
		void ShowStudentRankingPage();
		void RefreshAdminRankingTable();
		void RefreshStudentRankingTable();
		std::vector<RankingEntry> ComputeAdminRankings(
			const std::wstring& search,
			const std::wstring& course,
			const std::wstring& yearLevel,
			const std::wstring& semester,
			const std::wstring& academicYear);

		// Phase 8: Digital Report Card methods
		void BuildAdminReportCardPage(HWND parent);
		void BuildStudentReportCardPage(HWND parent);
		void BuildAdminDigitalIdPage(HWND parent);
		void BuildStudentDigitalIdPage(HWND parent);
		void ShowAdminDigitalIdPage();
		void ShowStudentDigitalIdPage();
		void RefreshDigitalIdTable();
		void PreviewSelectedDigitalId();
		void GenerateSelectedDigitalId();
		void SaveCurrentDigitalId(bool studentView);
		void OpenDigitalIdImage();
		void PrintMyDigitalId();
		void ValidateDigitalIdInput();

		// Phase 10: Student Portfolio
		void BuildAdminPortfolioPage(HWND parent);
		void BuildStudentPortfolioPage(HWND parent);
		void BuildAchievementFormPage(HWND parent);
		void ShowAdminPortfolioPage();
		void ShowStudentPortfolioPage();
		void RefreshPortfolioStudentTable();
		void RefreshPortfolioView(PortfolioViewControls& view, const std::wstring& studentId);
		void ShowAchievementForm(const AchievementRecord* record);
		void SaveAchievementForm();
		void DeleteSelectedAchievement();
		void RefreshSelectedAdminPortfolio();

		// Phase 11: Activity Logs
		void BuildActivityLogsPage(HWND parent);
		void ShowActivityLogsPage();
		void RefreshActivityLogs();
		void ShowSelectedActivityLog();
		void BuildDocumentRequestsPage(HWND parent);
		void ShowDocumentRequestsPage();
		void LayoutDocumentRequestsPage();
		void RefreshDocumentRequests();
		void LoadSelectedDocumentRequestForReview();
		void SubmitDocumentRequest();
		void SaveDocumentRequestReview();
		void BuildLostFoundPage(HWND parent);
		void ShowLostFoundPage();
		void RefreshLostFound();
		void LoadSelectedLostFound();
		void SubmitLostFoundReport();
		void SubmitLostFoundClaim();
		void SaveLostFoundItem();
		void ReviewLostFoundClaim(bool approve);
		void ArchiveLostFoundItem();
		void BrowseLostFoundPhoto();
		void OpenLostFoundPhoto();
		void RecordActivity(const Account& actor, const std::wstring& action,
			const std::wstring& module, const std::wstring& details = L"");
		void ShowAdminReportCardPage();
		void ShowStudentReportCardPage();
		void RefreshAdminReportCardTable();
		void RefreshStudentReportCardTable();
		void ShowReportCardPreview(const ReportCardData& data);
		ReportCardData BuildReportCardData(const std::wstring& studentId,
			const std::wstring& semester, const std::wstring& academicYear);
		bool GenerateReportCardPDF(const ReportCardData& data, HWND owner);
		void HandleLogin();
		void HandleRegistration();
		void HandleSetup();
		bool ChooseProfilePicture(HWND owner, HWND previewControl);
		void RemoveProfilePicture(HWND previewControl);
		void SetPreview(HWND previewControl, const std::wstring& path);
		void SetDefaultPreview(HWND previewControl);
		void ClearPreview(HWND previewControl);
		void SetMessage(HWND page, const std::wstring& message, bool error);
		void SetDefaultControlFont(HWND control);
		// Phase 12: Teacher Management, Dashboard & Approval Workflow
		void BuildTeacherDashboardPage(HWND parent);
		void BuildTeacherManagementPage(HWND parent);
		void BuildTeacherFormPage(HWND parent);
		void BuildAdminApprovalPage(HWND parent);
		void ShowTeacherDashboardPage();
		void ShowTeacherManagementPage();
		void ShowTeacherFormPage(const std::wstring& teacherId, bool isEdit);
		void ShowAdminApprovalPage();
		void RefreshTeacherDashboard();
		void RefreshTeacherManagement();
		void RefreshTeacherFormAssignments();
		void RefreshAdminApproval();
		void HandleTeacherSave();
		void HandleTeacherPasswordReset();
		void HandleTeacherRequestSubmit();
		void HandleAdminRequestDecision(bool approve);
		void BuildTeacherStudentsPage(HWND parent);
		void ShowTeacherStudentsPage(const TeacherAssignmentRecord& assignment);
		void RefreshTeacherEnrolledStudents();
		bool HandleTeacherGradeRequestSubmitFromEnrolled();
		void UpdateTeacherDetailPanel(int assignIndex);
		void BuildTeacherChangePassPage(HWND parent);
		void ShowTeacherChangePassPage();
		void HandleTeacherChangePassword();
		void BuildTeacherProfilePage(HWND parent);
		void ShowTeacherProfilePage();
		void BuildTeacherRequestsPage(HWND parent);
		void ShowTeacherRequestsPage();
		void PopulateTeacherRequestStudents();
		void HandleTeacherRequestPageSubmit();
		void BuildTeacherHistoryPage(HWND parent);
		void ShowTeacherHistoryPage();
		void RefreshTeacherHistoryPage();

		void Logout();
		void Cleanup();
		static bool GetText(HWND parent, int controlId, std::wstring& value);
	};
}
