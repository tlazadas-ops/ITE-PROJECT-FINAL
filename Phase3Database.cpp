// Phase 3: standard C++ text-file persistence for student and academic records.
#include "Phase1App.h"

#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <initializer_list>
#include <map>
#include <set>
#include <cwctype>
#include <cmath>

#pragma comment(lib, "shell32.lib")

namespace dfcamclp
{
namespace
{
    namespace fs = std::filesystem;
    using Row = std::vector<std::wstring>;
    using Rows = std::vector<Row>;
    struct Store
    {
        fs::path root;
        Rows students, grades, attendance, ids, achievements, logs, teachers, assignments, requests;
        Rows documentRequests, lostFoundItems, lostFoundClaims;
        bool open = false;
    } g;

    const Row kStudentHeader{L"student_id",L"first_name",L"middle_name",L"last_name",L"full_name",L"gender",L"date_of_birth",L"email",L"contact_number",L"address",L"program",L"year_level",L"section",L"academic_status",L"enrollment_date",L"profile_picture",L"created_at",L"updated_at"};
    const Row kGradeHeader{L"grade_id",L"student_id",L"student_name",L"subject_code",L"subject_name",L"units",L"grade",L"semester",L"academic_year",L"created_at",L"updated_at"};
    const Row kAttendanceHeader{L"attendance_id",L"student_id",L"student_name",L"course",L"year_level",L"section",L"attend_date",L"time_in",L"time_out",L"status",L"remarks",L"created_at",L"updated_at"};
    const Row kIdHeader{L"student_id",L"token",L"status",L"created_at"};
    const Row kAchievementHeader{L"achievement_id",L"student_id",L"title",L"description",L"academic_year",L"semester",L"date_awarded",L"recognition",L"created_at",L"updated_at"};
    const Row kLogHeader{L"log_id",L"account_id",L"username",L"role",L"action",L"module",L"details",L"created_at"};
    const Row kTeacherHeader{L"teacher_id",L"full_name",L"email",L"contact_number",L"department",L"status",L"created_at",L"employee_id",L"specialization"};
    const Row kAssignmentHeader{L"assignment_id",L"teacher_id",L"subject_code",L"section",L"academic_year",L"semester",L"created_at"};
    const Row kRequestHeader{L"request_id",L"teacher_id",L"teacher_name",L"student_id",L"subject_code",L"request_type",L"original_values",L"proposed_values",L"reason",L"status",L"submitted_at",L"reviewed_by",L"reviewed_at",L"admin_remarks"};
    const Row kDocumentRequestHeader{L"request_id",L"student_id",L"student_name",L"document_type",L"purpose",L"request_date",L"status",L"remarks",L"submitted_at",L"updated_at",L"processed_by",L"processed_at",L"released_at"};
    const Row kLostFoundHeader{L"item_id",L"reported_by",L"reporter_name",L"item_name",L"category",L"description",L"report_type",L"location",L"incident_date",L"image_path",L"status",L"created_at",L"updated_at",L"resolved_at"};
    const Row kLostFoundClaimHeader{L"claim_id",L"item_id",L"claimant_student_id",L"claimant_name",L"claim_description",L"verification_remarks",L"status",L"submitted_at",L"reviewed_at",L"reviewed_by"};

    std::string Utf8(const std::wstring& s)
    {
        if (s.empty()) return {};
        int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);
        if(n<=0) return {};
        std::string out((size_t)n,'\0');
        WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),out.data(),n,nullptr,nullptr);
        return out;
    }
    std::wstring Wide(const std::string& s)
    {
        if(s.empty()) return {};
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
        if(n<=0) return {};
        std::wstring out((size_t)n,L'\0');
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),out.data(),n);
        return out;
    }
    bool ParseCsvLine(const std::string& line, Row& fields)
    {
        fields.clear(); std::string cell; bool quoted=false, closed=false;
        for(size_t i=0;i<line.size();++i){char c=line[i];
            if(quoted){if(c=='"'){if(i+1<line.size()&&line[i+1]=='"'){cell.push_back('"');++i;}else{quoted=false;closed=true;}}else cell.push_back(c);}
            else if(c==',' ){fields.push_back(Wide(cell));cell.clear();closed=false;}
            else if(c=='"'&&cell.empty()&&!closed) quoted=true;
            else if((c=='\r'||c=='\n')&&i+1==line.size()) break;
            else if(closed) return false;
            else cell.push_back(c);
        }
        if(quoted) return false;
        fields.push_back(Wide(cell));
        return true;
    }
    std::string Csv(const Row& row)
    {
        std::string out;
        for(size_t i=0;i<row.size();++i){if(i)out.push_back(',');out.push_back('"');for(char c:Utf8(row[i])){if(c=='"')out.push_back('"');out.push_back(c);}out.push_back('"');}
        out += "\r\n"; return out;
    }
    bool ReadTable(const fs::path& path,const Row& header,Rows& rows,std::wstring& error)
    {
        rows.clear();std::ifstream in(path,std::ios::binary);if(!in){error=L"Cannot read text data file: "+path.wstring();return false;}
        std::string doc((std::istreambuf_iterator<char>(in)),{});if(in.bad()){error=L"Error while reading text data file: "+path.wstring();return false;}
        size_t pos=doc.size()>=3&&(unsigned char)doc[0]==0xEF&&(unsigned char)doc[1]==0xBB&&(unsigned char)doc[2]==0xBF?3:0;
        Rows parsedRows;Row row;std::string cell;bool quoted=false,closed=false;size_t recordNo=0;
        auto finishField=[&](){row.push_back(Wide(cell));cell.clear();closed=false;};
        auto finishRow=[&]()->bool{finishField();++recordNo;if(recordNo==1){if(row!=header)return false;}else{if(row.size()!=header.size())return false;parsedRows.push_back(row);}row.clear();return true;};
        for(;pos<doc.size();++pos){char c=doc[pos];
            if(quoted){if(c=='"'){if(pos+1<doc.size()&&doc[pos+1]=='"'){cell.push_back('"');++pos;}else{quoted=false;closed=true;}}else cell.push_back(c);continue;}
            if(c==',' ){finishField();continue;}
            if(c=='\r'||c=='\n'){if(closed||!row.empty()||!cell.empty()){if(!finishRow()){error=L"Malformed CSV record "+std::to_wstring(recordNo+1)+L" in "+path.wstring()+L". The file was left unchanged.";return false;}}if(c=='\r'&&pos+1<doc.size()&&doc[pos+1]=='\n')++pos;continue;}
            if(c=='"'&&cell.empty()&&!closed){quoted=true;continue;}
            if(c=='"'||closed){error=L"Malformed quoting in "+path.wstring()+L". The file was left unchanged.";return false;}
            cell.push_back(c);
        }
        if(quoted){error=L"Unclosed quoted field in "+path.wstring()+L". The file was left unchanged.";return false;}
        if(!row.empty()||!cell.empty()||closed){if(!finishRow()){error=L"Malformed final record in "+path.wstring()+L". The file was left unchanged.";return false;}}
        if(recordNo==0){error=L"Text data file has no header: "+path.wstring();return false;}rows.swap(parsedRows);return true;
    }
    bool WriteTable(const fs::path& path,const Row& header,const Rows& rows,std::wstring& error)
    {
        fs::path temp=path;temp += L".tmp."+std::to_wstring(GetCurrentProcessId());
        {std::ofstream out(temp,std::ios::binary|std::ios::trunc);if(!out){error=L"Cannot create temporary data file: "+temp.wstring();return false;}
            out.write("\xEF\xBB\xBF",3);out<<Csv(header);for(const auto&r:rows){if(r.size()!=header.size()){error=L"Invalid record width for "+path.wstring();out.close();fs::remove(temp);return false;}out<<Csv(r);}out.flush();if(!out){error=L"Cannot write text data file: "+temp.wstring();out.close();fs::remove(temp);return false;}}
        BOOL ok=fs::exists(path)?ReplaceFileW(path.c_str(),temp.c_str(),nullptr,REPLACEFILE_IGNORE_MERGE_ERRORS,nullptr,nullptr):MoveFileW(temp.c_str(),path.c_str());
        if(!ok){error=L"Cannot safely replace text data file: "+path.wstring();DeleteFileW(temp.c_str());return false;}return true;
    }
    bool EnsureTable(const fs::path& p,const Row& h,std::wstring& e){if(fs::exists(p))return true;return WriteTable(p,h,{},e);}
    bool Save(const wchar_t* file,const Row& header,const Rows& rows,std::wstring& error){return WriteTable(g.root/file,header,rows,error);}
    std::wstring Get(const Row&r,size_t i){return i<r.size()?r[i]:L"";}
    int64_t Num(const Row&r,size_t i){try{return std::stoll(Get(r,i));}catch(...){return 0;}}
    double Real(const Row&r,size_t i){try{return std::stod(Get(r,i));}catch(...){return 0.0;}}
    std::wstring N(int64_t n){return std::to_wstring(n);}
    std::wstring D(double d){std::wostringstream o;o<<std::setprecision(15)<<d;return o.str();}
    bool CI(const std::wstring&a,const std::wstring&b){return ToLower(a)==ToLower(b);}
    bool Has(const std::wstring&a,const std::wstring&b){return ToLower(a).find(ToLower(b))!=std::wstring::npos;}
    bool AllFilter(const std::wstring& x,const wchar_t* all){return x.empty()||x==L"All"||x==all;}
    std::wstring DataRoot()
    {
        PWSTR p=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p)))return {};
        fs::path root=fs::path(p)/L"DFCAMCLP"/L"StudentRecordSystem"/L"data";CoTaskMemFree(p);
        std::error_code ec;fs::create_directories(root,ec);return ec?L"":root.wstring();
    }
    StudentRecord Student(const Row&r){StudentRecord x;x.studentId=Get(r,0);x.firstName=Get(r,1);x.middleName=Get(r,2);x.lastName=Get(r,3);x.fullName=Get(r,4);x.gender=Get(r,5);x.dateOfBirth=Get(r,6);x.email=Get(r,7);x.contactNumber=Get(r,8);x.address=Get(r,9);x.program=Get(r,10);x.yearLevel=Get(r,11);x.section=Get(r,12);x.academicStatus=Get(r,13);x.enrollmentDate=Get(r,14);x.profilePicturePath=Get(r,15);return x;}
    Row StudentRow(const StudentRecord&x){return{x.studentId,x.firstName,x.middleName,x.lastName,x.fullName,x.gender,x.dateOfBirth,x.email,x.contactNumber,x.address,x.program,x.yearLevel,x.section,x.academicStatus,x.enrollmentDate,x.profilePicturePath,L"",L""};}
    GradeRecord Grade(const Row&r){GradeRecord x;x.gradeId=Num(r,0);x.studentId=Get(r,1);x.studentName=Get(r,2);x.subjectCode=Get(r,3);x.subjectName=Get(r,4);x.units=Real(r,5);x.grade=Real(r,6);x.semester=Get(r,7);x.academicYear=Get(r,8);x.createdAt=Get(r,9);x.updatedAt=Get(r,10);return x;}
    Row GradeRow(const GradeRecord&x){return{N(x.gradeId),x.studentId,x.studentName,x.subjectCode,x.subjectName,D(x.units),D(x.grade),x.semester,x.academicYear,x.createdAt,x.updatedAt};}
    AttendanceRecord Attend(const Row&r){AttendanceRecord x;x.attendanceId=Num(r,0);x.studentId=Get(r,1);x.studentName=Get(r,2);x.course=Get(r,3);x.yearLevel=Get(r,4);x.section=Get(r,5);x.attendanceDate=Get(r,6);x.timeIn=Get(r,7);x.timeOut=Get(r,8);x.status=Get(r,9);x.remarks=Get(r,10);x.createdAt=Get(r,11);x.updatedAt=Get(r,12);return x;}
    Row AttendRow(const AttendanceRecord&x){return{N(x.attendanceId),x.studentId,x.studentName,x.course,x.yearLevel,x.section,x.attendanceDate,x.timeIn,x.timeOut,x.status,x.remarks,x.createdAt,x.updatedAt};}
    AchievementRecord Achievement(const Row&r){AchievementRecord x;x.achievementId=Num(r,0);x.studentId=Get(r,1);x.title=Get(r,2);x.description=Get(r,3);x.academicYear=Get(r,4);x.semester=Get(r,5);x.dateAwarded=Get(r,6);x.recognition=Get(r,7);return x;}
    Row AchievementRow(const AchievementRecord&x){return{N(x.achievementId),x.studentId,x.title,x.description,x.academicYear,x.semester,x.dateAwarded,x.recognition,L"",L""};}
    DocumentRequestRecord DocumentRequest(const Row&r)
    {
        DocumentRequestRecord x;x.requestId=Get(r,0);x.studentId=Get(r,1);x.studentName=Get(r,2);x.documentType=Get(r,3);x.purpose=Get(r,4);x.requestDate=Get(r,5);x.status=Get(r,6);x.remarks=Get(r,7);x.submittedAt=Get(r,8);x.updatedAt=Get(r,9);x.processedBy=Get(r,10);x.processedAt=Get(r,11);x.releasedAt=Get(r,12);return x;
    }
    Row DocumentRequestRow(const DocumentRequestRecord&x)
    {
        return{x.requestId,x.studentId,x.studentName,x.documentType,x.purpose,x.requestDate,x.status,x.remarks,x.submittedAt,x.updatedAt,x.processedBy,x.processedAt,x.releasedAt};
    }
    LostFoundRecord LostFound(const Row&r)
    {
        LostFoundRecord x;x.itemId=Get(r,0);x.reportedBy=Get(r,1);x.reporterName=Get(r,2);x.itemName=Get(r,3);x.category=Get(r,4);x.description=Get(r,5);x.reportType=Get(r,6);x.location=Get(r,7);x.incidentDate=Get(r,8);x.imagePath=Get(r,9);x.status=Get(r,10);x.createdAt=Get(r,11);x.updatedAt=Get(r,12);x.resolvedAt=Get(r,13);return x;
    }
    Row LostFoundRow(const LostFoundRecord&x)
    {
        return{x.itemId,x.reportedBy,x.reporterName,x.itemName,x.category,x.description,x.reportType,x.location,x.incidentDate,x.imagePath,x.status,x.createdAt,x.updatedAt,x.resolvedAt};
    }
    LostFoundClaimRecord LostFoundClaim(const Row&r)
    {
        LostFoundClaimRecord x;x.claimId=Get(r,0);x.itemId=Get(r,1);x.claimantStudentId=Get(r,2);x.claimantName=Get(r,3);x.claimDescription=Get(r,4);x.verificationRemarks=Get(r,5);x.status=Get(r,6);x.submittedAt=Get(r,7);x.reviewedAt=Get(r,8);x.reviewedBy=Get(r,9);return x;
    }
    Row LostFoundClaimRow(const LostFoundClaimRecord&x)
    {
        return{x.claimId,x.itemId,x.claimantStudentId,x.claimantName,x.claimDescription,x.verificationRemarks,x.status,x.submittedAt,x.reviewedAt,x.reviewedBy};
    }
    bool OneOf(const std::wstring& value, std::initializer_list<const wchar_t*> allowed)
    {
        return std::any_of(allowed.begin(), allowed.end(), [&](const wchar_t* item) { return CI(value, item); });
    }
    bool ValidDocumentType(const std::wstring& value)
    {
        return OneOf(value, {L"Certificate of Enrollment",L"Certificate of Good Moral",L"Transcript of Records Request",L"Grade Certification"});
    }
    bool ValidDocumentStatus(const std::wstring& value)
    {
        return OneOf(value, {L"Pending",L"Processing",L"Ready for Release",L"Released",L"Rejected"});
    }
    bool ValidLostFoundCategory(const std::wstring& value)
    {
        return OneOf(value, {L"Electronics",L"School Supplies",L"Personal Belongings",L"Clothing",L"Accessories",L"Other"});
    }
    bool ValidLostFoundStatus(const std::wstring& value)
    {
        // Keep Phase 13 values readable for existing TXT records while using
        // the more descriptive Phase 15 workflow for new reports.
        return OneOf(value, {L"Reported",L"Under Review",L"Available",L"Claim Pending",L"Claimed",L"Resolved",L"Archived",L"Open",L"Closed"});
    }
    bool ValidClaimStatus(const std::wstring& value)
    {
        return OneOf(value, {L"Pending",L"Approved",L"Rejected"});
    }
    bool Fits(const std::wstring& value, size_t maxLength)
    {
        return value.size() <= maxLength;
    }
    bool ValidAdminActor(const Account& actor, std::wstring& error)
    {
        if (!actor.active || actor.accountId.empty() || actor.role != Role::Admin)
        {
            error = L"Administrator access is required for this operation.";
            return false;
        }
        return true;
    }
    bool ValidDocumentProcessor(const Account& actor, std::wstring& error)
    {
        if (!actor.active || actor.accountId.empty() || (actor.role != Role::Admin && actor.role != Role::Registrar))
        {
            error = L"Administrator or Registrar access is required for document request processing.";
            return false;
        }
        return true;
    }
    bool StudentActor(const Account& actor, std::wstring& studentId, std::wstring& studentName, std::wstring& error)
    {
        if (!actor.active || actor.accountId.empty() || actor.role != Role::Student || actor.linkedStudentId.empty())
        {
            error = L"An active student account linked to a student record is required.";
            return false;
        }
        auto student = std::find_if(g.students.begin(), g.students.end(), [&](const Row& r) { return CI(Get(r, 0), actor.linkedStudentId); });
        if (student == g.students.end())
        {
            error = L"The signed-in student's linked record could not be found.";
            return false;
        }
        StudentRecord profile = Student(*student);
        studentId = profile.studentId;
        studentName = profile.fullName;
        if (studentName.empty())
        {
            studentName = profile.firstName;
            if (!profile.middleName.empty()) studentName += (studentName.empty() ? L"" : L" ") + profile.middleName;
            if (!profile.lastName.empty()) studentName += (studentName.empty() ? L"" : L" ") + profile.lastName;
        }
        if (studentName.empty()) studentName = studentId;
        return true;
    }
    std::wstring UniqueTextId(const Rows& rows)
    {
        constexpr wchar_t zeroGuid[] = L"{00000000-0000-0000-0000-000000000000}";
        for (int attempt = 0; attempt < 8; ++attempt)
        {
            std::wstring id = NewId();
            if (id.empty() || id == zeroGuid) continue;
            if (std::none_of(rows.begin(), rows.end(), [&](const Row& row) { return CI(Get(row, 0), id); })) return id;
        }
        return {};
    }
    bool ValidAchievement(const AchievementRecord&r,std::wstring&e){if(r.studentId.empty()||r.title.empty()||r.description.empty()||r.dateAwarded.empty()){e=L"Student, title, description, and award date are required.";return false;}if(r.title.size()>120||r.description.size()>1200||r.academicYear.size()>24||r.semester.size()>40||r.recognition.size()>200){e=L"One or more achievement fields exceed the allowed length.";return false;}if(r.academicYear.empty()&&r.semester.empty()){e=L"Enter an academic year or semester for this achievement.";return false;}if(!IsValidDate(r.dateAwarded)){e=L"Enter a valid award date in YYYY-MM-DD format.";return false;}return true;}
    int64_t NextId(const Rows&r){int64_t n=0;for(const auto&x:r)n=(std::max)(n,Num(x,0));return n+1;}
    bool PositiveInteger(const std::wstring&s){if(s.empty())return false;try{size_t n=0;auto v=std::stoll(s,&n);return n==s.size()&&v>0;}catch(...){return false;}}
    bool ValidNumber(const std::wstring&s){if(s.empty())return false;try{size_t n=0;double v=std::stod(s,&n);return n==s.size()&&std::isfinite(v);}catch(...){return false;}}
    bool ValidateLoadedData(std::wstring&e)
    {
        auto hasStudent=[](const std::wstring&id){return std::any_of(g.students.begin(),g.students.end(),[&](const Row&r){return CI(Get(r,0),id);});};
        std::set<std::wstring> keys;for(const auto&r:g.students){auto id=ToLower(Get(r,0));if(id.empty()||!keys.insert(id).second){e=L"Student text file contains a blank or duplicate student ID.";return false;}}
        keys.clear();std::set<std::wstring> uniqueGrades;for(const auto&r:g.grades){auto key=ToLower(Get(r,1))+L"|"+ToLower(Get(r,3))+L"|"+Get(r,7)+L"|"+Get(r,8);if(!PositiveInteger(Get(r,0))||!hasStudent(Get(r,1))||!ValidNumber(Get(r,5))||!ValidNumber(Get(r,6))||!keys.insert(Get(r,0)).second||!uniqueGrades.insert(key).second){e=L"Grades text file contains an invalid ID, number, relationship, or duplicate entry.";return false;}}
        keys.clear();uniqueGrades.clear();for(const auto&r:g.attendance){auto key=ToLower(Get(r,1))+L"|"+Get(r,6);if(!PositiveInteger(Get(r,0))||!hasStudent(Get(r,1))||Get(r,6).empty()||!keys.insert(Get(r,0)).second||!uniqueGrades.insert(key).second){e=L"Attendance text file contains an invalid ID, relationship, or duplicate student/date entry.";return false;}}
        keys.clear();uniqueGrades.clear();for(const auto&r:g.ids)if(!hasStudent(Get(r,0))||Get(r,1).empty()||!keys.insert(ToLower(Get(r,0))).second||!uniqueGrades.insert(Get(r,1)).second){e=L"Digital student ID text file contains an invalid or duplicate record.";return false;}
        keys.clear();for(const auto&r:g.achievements)if(!PositiveInteger(Get(r,0))||!hasStudent(Get(r,1))||!keys.insert(Get(r,0)).second){e=L"Portfolio text file contains an invalid or duplicate record.";return false;}
        keys.clear();for(const auto&r:g.logs)if(!PositiveInteger(Get(r,0))||!keys.insert(Get(r,0)).second){e=L"Activity log text file contains an invalid or duplicate record.";return false;}
        keys.clear();std::set<std::wstring> activeDocumentKeys;
        for(const auto&r:g.documentRequests)
        {
            auto id=ToLower(Get(r,0));
            if(id.empty()||!hasStudent(Get(r,1))||Get(r,2).empty()||!ValidDocumentType(Get(r,3))||Get(r,4).empty()||!IsValidDate(Get(r,5))||!ValidDocumentStatus(Get(r,6))||Get(r,8).empty()||Get(r,9).empty()||!keys.insert(id).second)
            {e=L"Document requests data contains an invalid, incomplete, or duplicate record.";return false;}
            if(OneOf(Get(r,6),{L"Pending",L"Processing",L"Ready for Release"}))
            {
                auto duplicateKey=ToLower(Get(r,1))+L"|"+ToLower(Get(r,3));
                if(!activeDocumentKeys.insert(duplicateKey).second){e=L"Document requests data contains more than one active request for the same student and document type.";return false;}
            }
        }
        keys.clear();
        for(const auto&r:g.lostFoundItems)
        {
            auto id=ToLower(Get(r,0));
            if(id.empty()||!hasStudent(Get(r,1))||Get(r,2).empty()||Get(r,3).empty()||!ValidLostFoundCategory(Get(r,4))||Get(r,5).empty()||!OneOf(Get(r,6),{L"Lost",L"Found"})||Get(r,7).empty()||!IsValidDate(Get(r,8))||!ValidLostFoundStatus(Get(r,10))||Get(r,11).empty()||Get(r,12).empty()||!keys.insert(id).second)
            {e=L"Lost-and-found items data contains an invalid, incomplete, or duplicate record.";return false;}
            if(CI(Get(r,6),L"Lost")&&OneOf(Get(r,10),{L"Available",L"Claim Pending",L"Claimed"}))
            {e=L"A lost report cannot use a found-item availability or claim status.";return false;}
        }
        keys.clear();std::set<std::wstring> outstandingClaims;std::set<std::wstring> approvedClaims;
        for(const auto&r:g.lostFoundClaims)
        {
            auto id=ToLower(Get(r,0));
            auto item=std::find_if(g.lostFoundItems.begin(),g.lostFoundItems.end(),[&](const Row& x){return CI(Get(x,0),Get(r,1));});
            if(id.empty()||item==g.lostFoundItems.end()||!hasStudent(Get(r,2))||Get(r,3).empty()||Get(r,4).empty()||!ValidClaimStatus(Get(r,6))||Get(r,7).empty()||!keys.insert(id).second||!CI(Get(*item,6),L"Found")||CI(Get(*item,1),Get(r,2)))
            {e=L"Lost-and-found claims data contains an invalid, incomplete, or duplicate record.";return false;}
            if(CI(Get(r,6),L"Pending")&&!outstandingClaims.insert(ToLower(Get(r,1))+L"|"+ToLower(Get(r,2))).second)
            {e=L"Lost-and-found data contains duplicate pending claims by the same student for one item.";return false;}
            if(CI(Get(r,6),L"Approved")&&!approvedClaims.insert(ToLower(Get(r,1))).second)
            {e=L"Lost-and-found data contains more than one approved claim for one item.";return false;}
            if(OneOf(Get(r,6),{L"Approved",L"Rejected"})&&(Get(r,8).empty()||Get(r,9).empty()))
            {e=L"A reviewed lost-and-found claim is missing reviewer information.";return false;}
        }
        for(const auto&r:g.lostFoundItems)if(CI(Get(r,10),L"Claimed")&&std::none_of(g.lostFoundClaims.begin(),g.lostFoundClaims.end(),[&](const Row& claim){return CI(Get(claim,1),Get(r,0))&&CI(Get(claim,6),L"Approved");}))
        {e=L"A claimed item must have an approved claim record.";return false;}
        return true;
    }
    const StudentRecord* LookupStudent(const std::wstring&id){static thread_local StudentRecord x;for(const auto&r:g.students)if(CI(Get(r,0),id)){x=Student(r);return &x;}return nullptr;}
    std::vector<GradeRecord> ValidFilteredGrades(const std::wstring&yr,const std::wstring&sem,const std::wstring&course,const std::wstring&level){std::vector<GradeRecord> out;for(const auto&r:g.grades){auto x=Grade(r);auto s=LookupStudent(x.studentId);if(!s||x.units<=0||x.grade<1||x.grade>5)continue;if(!AllFilter(yr,L"All Years")&&x.academicYear!=yr)continue;if(!AllFilter(sem,L"All Semesters")&&x.semester!=sem)continue;if(!AllFilter(course,L"All Courses")&&!CI(s->program,course))continue;if(!AllFilter(level,L"All Years")&&!CI(s->yearLevel,level))continue;out.push_back(x);}return out;}
    std::vector<CategoryAverage> GroupGwa(const std::vector<GradeRecord>&grades,int mode)
    {
        struct A{double weighted=0,units=0,raw=0;int count=0;std::set<std::wstring> students;std::wstring label;};std::map<std::wstring,A> groups;
        for(const auto&g0:grades){const auto*s=LookupStudent(g0.studentId);if(!s)continue;std::wstring key=mode==0?s->program:mode==1?s->yearLevel:mode==2?g0.semester:g0.subjectCode;if(key.empty())continue;auto&a=groups[key];a.label=mode==3?g0.subjectName:L"";a.weighted+=g0.grade*g0.units;a.units+=g0.units;a.raw+=g0.grade;a.count++;a.students.insert(ToLower(g0.studentId));}
        std::vector<CategoryAverage> out;for(auto&it:groups){CategoryAverage a;a.category=it.first;a.subLabel=it.second.label;a.averageGwa=mode==3?(it.second.count?it.second.raw/it.second.count:0):(it.second.units?it.second.weighted/it.second.units:0);a.count=mode==3?it.second.count:(int)it.second.students.size();a.totalUnits=mode==3?(it.second.count?it.second.units/it.second.count:0):it.second.units;out.push_back(a);}std::sort(out.begin(),out.end(),[mode](const auto&a,const auto&b){if(mode==1||mode==2)return a.category<b.category;return a.averageGwa<b.averageGwa;});if(mode==3&&out.size()>50)out.resize(50);return out;
    }
}

    bool StudentDatabase::Open(std::wstring&error)
{
    if(g.open)return true;std::wstring root=DataRoot();if(root.empty()){error=L"Cannot create the local application data folder.";return false;}g.root=root;
    wchar_t exe[MAX_PATH]{};GetModuleFileNameW(nullptr,exe,MAX_PATH);fs::path seed=fs::path(exe).parent_path()/L"data";
    const struct{const wchar_t*name;const Row*head;Rows*rows;} tables[]={
        {L"students.txt",&kStudentHeader,&g.students},
        {L"grades.txt",&kGradeHeader,&g.grades},
        {L"attendance.txt",&kAttendanceHeader,&g.attendance},
        {L"digital_student_ids.txt",&kIdHeader,&g.ids},
        {L"student_achievements.txt",&kAchievementHeader,&g.achievements},
        {L"activity_logs.txt",&kLogHeader,&g.logs},
        {L"teacher_accounts.txt",&kTeacherHeader,&g.teachers},
        {L"teacher_assignments.txt",&kAssignmentHeader,&g.assignments},
        {L"teacher_requests.txt",&kRequestHeader,&g.requests},
        {L"document_requests.txt",&kDocumentRequestHeader,&g.documentRequests},
        {L"lost_found_items.txt",&kLostFoundHeader,&g.lostFoundItems},
        {L"lost_found_claims.txt",&kLostFoundClaimHeader,&g.lostFoundClaims}
    };
    for(auto&t:tables){auto p=g.root/t.name;if(!fs::exists(p)){std::error_code ec;auto from=seed/t.name;if(fs::exists(from))fs::copy_file(from,p,fs::copy_options::none,ec);if(ec){error=L"Cannot initialize data file: "+p.wstring();g={};return false;}}if(!EnsureTable(p,*t.head,error)||!ReadTable(p,*t.head,*t.rows,error)){g={};return false;}}
    if(!ValidateLoadedData(error)){g={};return false;}g.open=true;dbPath_=g.root.wstring();return true;
}
void StudentDatabase::Close(){g.open=false;g.students.clear();g.grades.clear();g.attendance.clear();g.ids.clear();g.achievements.clear();g.logs.clear();g.teachers.clear();g.assignments.clear();g.requests.clear();g.documentRequests.clear();g.lostFoundItems.clear();g.lostFoundClaims.clear();}
const std::wstring& StudentDatabase::Path()const{return dbPath_;}
bool StudentDatabase::CreateSchema(std::wstring&){return true;}
bool StudentDatabase::EqualCI(const std::wstring&a,const std::wstring&b)const{return CI(a,b);}
bool StudentDatabase::MigrateFromStore(const std::vector<StudentRecord>&records,std::wstring&error){for(const auto&r:records)if(!Exists(r.studentId)&&!InsertOrReplace(r,error))return false;return true;}
bool StudentDatabase::InsertOrReplace(const StudentRecord&r,std::wstring&e){if(!g.open||r.studentId.empty()){e=L"A student ID is required.";return false;}Rows next=g.students;auto i=std::find_if(next.begin(),next.end(),[&](const Row&x){return CI(Get(x,0),r.studentId);});if(i==next.end())next.push_back(StudentRow(r));else *i=StudentRow(r);if(!Save(L"students.txt",kStudentHeader,next,e))return false;g.students.swap(next);return true;}
bool StudentDatabase::UpdateRecord(const std::wstring& oldStudentId, const StudentRecord& record, std::wstring& error)
{
    if (!g.open) { error = L"Text storage is not open."; return false; }
    if (record.studentId.empty()) { error = L"A student ID is required."; return false; }
    Rows students = g.students;
    auto student = std::find_if(students.begin(), students.end(), [&](const Row& row) { return CI(Get(row, 0), oldStudentId); });
    if (student == students.end()) { error = L"Student record not found."; return false; }
    if (!CI(oldStudentId, record.studentId) && std::any_of(students.begin(), students.end(), [&](const Row& row) { return CI(Get(row, 0), record.studentId); }))
    { error = L"A student with that ID already exists."; return false; }
    *student = StudentRow(record);
    if (!Save(L"students.txt", kStudentHeader, students, error)) return false;
    g.students.swap(students);

    if (!CI(oldStudentId, record.studentId))
    {
        auto cascade = [&](Rows& rows, size_t column) { for (auto& row : rows) if (CI(Get(row, column), oldStudentId)) row[column] = record.studentId; };
        Rows grades = g.grades, attendance = g.attendance, ids = g.ids, achievements = g.achievements;
        Rows documentRequests = g.documentRequests, lostFoundItems = g.lostFoundItems, lostFoundClaims = g.lostFoundClaims;
        cascade(grades, 1); cascade(attendance, 1); cascade(ids, 0); cascade(achievements, 1);
        cascade(documentRequests, 1); cascade(lostFoundItems, 1); cascade(lostFoundClaims, 2);
        if (!Save(L"grades.txt", kGradeHeader, grades, error) ||
            !Save(L"attendance.txt", kAttendanceHeader, attendance, error) ||
            !Save(L"digital_student_ids.txt", kIdHeader, ids, error) ||
            !Save(L"student_achievements.txt", kAchievementHeader, achievements, error) ||
            !Save(L"document_requests.txt", kDocumentRequestHeader, documentRequests, error) ||
            !Save(L"lost_found_items.txt", kLostFoundHeader, lostFoundItems, error) ||
            !Save(L"lost_found_claims.txt", kLostFoundClaimHeader, lostFoundClaims, error)) return false;
        g.grades.swap(grades); g.attendance.swap(attendance); g.ids.swap(ids); g.achievements.swap(achievements);
        g.documentRequests.swap(documentRequests); g.lostFoundItems.swap(lostFoundItems); g.lostFoundClaims.swap(lostFoundClaims);
    }
    return true;
}
bool StudentDatabase::DeleteRecord(const std::wstring& studentId, std::wstring& error)
{
    auto hasServiceReferences = [&]()
    {
        return std::any_of(g.documentRequests.begin(), g.documentRequests.end(), [&](const Row& row) { return CI(Get(row, 1), studentId); }) ||
            std::any_of(g.lostFoundItems.begin(), g.lostFoundItems.end(), [&](const Row& row) { return CI(Get(row, 1), studentId); }) ||
            std::any_of(g.lostFoundClaims.begin(), g.lostFoundClaims.end(), [&](const Row& row) { return CI(Get(row, 2), studentId); });
    };
    if (HasGrades(studentId) || std::any_of(g.attendance.begin(), g.attendance.end(), [&](const Row& row) { return CI(Get(row, 1), studentId); }) || hasServiceReferences())
    { error = L"This student has linked academic, attendance, or service history and cannot be deleted."; return false; }
    Rows students = g.students, ids = g.ids, achievements = g.achievements;
    auto remove = [&](Rows& rows, size_t column) { rows.erase(std::remove_if(rows.begin(), rows.end(), [&](const Row& row) { return CI(Get(row, column), studentId); }), rows.end()); };
    auto originalSize = students.size(); remove(students, 0);
    if (students.size() == originalSize) { error = L"Student record not found."; return false; }
    remove(ids, 0); remove(achievements, 1);
    if (!Save(L"students.txt", kStudentHeader, students, error) || !Save(L"digital_student_ids.txt", kIdHeader, ids, error) || !Save(L"student_achievements.txt", kAchievementHeader, achievements, error)) return false;
    g.students.swap(students); g.ids.swap(ids); g.achievements.swap(achievements); return true;
}
bool StudentDatabase::Exists(const std::wstring&id)const{return std::any_of(g.students.begin(),g.students.end(),[&](const Row&r){return CI(Get(r,0),id);});}
std::vector<StudentRecord> StudentDatabase::LoadAll()const{std::vector<StudentRecord>v;for(auto&r:g.students)v.push_back(Student(r));std::sort(v.begin(),v.end(),[](auto&a,auto&b){return ToLower(a.fullName)<ToLower(b.fullName);});return v;}
std::vector<StudentRecord> StudentDatabase::Search(const std::wstring&t,const std::wstring&p,const std::wstring&y,const std::wstring&s)const{std::vector<StudentRecord>v;for(auto&r:g.students){auto x=Student(r);if(!t.empty()&&!Has(x.studentId,t)&&!Has(x.fullName,t)&&!Has(x.email,t)&&!Has(x.program,t))continue;if(!p.empty()&&!CI(x.program,p))continue;if(!y.empty()&&!CI(x.yearLevel,y))continue;if(!s.empty()&&!CI(x.academicStatus,s))continue;v.push_back(x);}std::sort(v.begin(),v.end(),[](auto&a,auto&b){return ToLower(a.fullName)<ToLower(b.fullName);});return v;}
const StudentRecord* StudentDatabase::FindById(const std::wstring&id)const{return LookupStudent(id);}
int StudentDatabase::CountAll()const{return(int)g.students.size();}
int StudentDatabase::CountActive()const{int n=0;for(auto&r:g.students){auto s=Student(r);if(!CI(s.academicStatus,L"Inactive")&&!CI(s.academicStatus,L"Graduated"))++n;}return n;}

bool StudentDatabase::GetDigitalStudentId(const std::wstring&id,DigitalStudentIdRecord&x)const{for(const auto&r:g.ids)if(CI(Get(r,0),id)){x.studentId=Get(r,0);x.token=Get(r,1);x.status=Get(r,2);x.createdAt=Get(r,3);return true;}return false;}
bool StudentDatabase::IssueDigitalStudentId(const std::wstring&id,const std::wstring&token,std::wstring&e){if(id.empty()||token.empty()||!Exists(id)){e=L"A valid student and QR token are required.";return false;}for(auto&r:g.ids)if(Get(r,1)==token&&!CI(Get(r,0),id)){e=L"That QR token is already assigned.";return false;}Rows next=g.ids;auto i=std::find_if(next.begin(),next.end(),[&](const Row&r){return CI(Get(r,0),id);});Row row{id,token,L"Active",CurrentUtc()};if(i==next.end())next.push_back(row);else *i=row;if(!Save(L"digital_student_ids.txt",kIdHeader,next,e))return false;g.ids.swap(next);return true;}
bool StudentDatabase::SetDigitalStudentIdStatus(const std::wstring&id,const std::wstring&s,std::wstring&e){if(s!=L"Active"&&s!=L"Inactive"&&s!=L"Expired"){e=L"Invalid student ID status.";return false;}Rows next=g.ids;auto i=std::find_if(next.begin(),next.end(),[&](const Row&r){return CI(Get(r,0),id);});if(i==next.end()){e=L"No digital ID exists for this student.";return false;}(*i)[2]=s;if(!Save(L"digital_student_ids.txt",kIdHeader,next,e))return false;g.ids.swap(next);return true;}
bool StudentDatabase::ValidateDigitalStudentIdToken(const std::wstring&t,DigitalStudentIdRecord&x)const{for(const auto&r:g.ids)if(Get(r,1)==t){x.studentId=Get(r,0);x.token=Get(r,1);x.status=Get(r,2);x.createdAt=Get(r,3);return true;}return false;}

std::vector<AchievementRecord> StudentDatabase::GetAchievements(const std::wstring&id)const{std::vector<AchievementRecord>v;for(auto&r:g.achievements)if(CI(Get(r,1),id))v.push_back(Achievement(r));std::sort(v.begin(),v.end(),[](auto&a,auto&b){return a.dateAwarded>b.dateAwarded||(a.dateAwarded==b.dateAwarded&&a.achievementId>b.achievementId);});return v;}
bool StudentDatabase::AddAchievement(AchievementRecord&r,std::wstring&e){if(!ValidAchievement(r,e)||!Exists(r.studentId))return false;for(auto&x:g.achievements)if(CI(Get(x,1),r.studentId)&&CI(Get(x,2),r.title)&&Get(x,4)==r.academicYear&&Get(x,5)==r.semester&&Get(x,6)==r.dateAwarded){e=L"This achievement is already recorded.";return false;}r.achievementId=NextId(g.achievements);Rows n=g.achievements;n.push_back(AchievementRow(r));if(!Save(L"student_achievements.txt",kAchievementHeader,n,e))return false;g.achievements.swap(n);return true;}
bool StudentDatabase::UpdateAchievement(const AchievementRecord&r,std::wstring&e){if(r.achievementId<=0||!ValidAchievement(r,e)||!Exists(r.studentId))return false;Rows n=g.achievements;auto i=std::find_if(n.begin(),n.end(),[&](auto&x){return Num(x,0)==r.achievementId;});if(i==n.end()){e=L"Achievement record not found.";return false;}*i=AchievementRow(r);if(!Save(L"student_achievements.txt",kAchievementHeader,n,e))return false;g.achievements.swap(n);return true;}
bool StudentDatabase::DeleteAchievement(int64_t id,std::wstring&e){Rows n=g.achievements;auto z=n.size();n.erase(std::remove_if(n.begin(),n.end(),[&](auto&r){return Num(r,0)==id;}),n.end());if(n.size()==z){e=L"Achievement record not found.";return false;}if(!Save(L"student_achievements.txt",kAchievementHeader,n,e))return false;g.achievements.swap(n);return true;}

bool StudentDatabase::AddActivityLog(const ActivityLogRecord&r,std::wstring&e){if(r.accountId.empty()||r.username.empty()||(r.role!=L"Admin"&&r.role!=L"Teacher"&&r.role!=L"Student"&&r.role!=L"Registrar")||r.action.empty()||r.module.empty()){e=L"Activity log identity, role, action, and module are required.";return false;}if(r.accountId.size()>128||r.username.size()>128||r.action.size()>160||r.module.size()>80||r.details.size()>1500){e=L"Activity log data exceeds the permitted length.";return false;}Rows n=g.logs;n.push_back({N(NextId(n)),r.accountId,r.username,r.role,r.action,r.module,r.details,r.createdAt.empty()?CurrentUtc():r.createdAt});if(!Save(L"activity_logs.txt",kLogHeader,n,e))return false;g.logs.swap(n);return true;}
std::vector<ActivityLogRecord> StudentDatabase::SearchActivityLogs(const std::wstring&u,const std::wstring&a,const std::wstring&role,const std::wstring&module,const std::wstring&from,const std::wstring&to,bool newest,std::wstring&e)const{std::vector<ActivityLogRecord>v;e.clear();if((!from.empty()&&!IsValidDate(from))||(!to.empty()&&!IsValidDate(to))){e=L"Activity log date filter is invalid.";return v;}for(auto&r:g.logs){auto date=Get(r,7);if(!u.empty()&&!Has(Get(r,2),u))continue;if(!a.empty()&&!Has(Get(r,4),a)&&!Has(Get(r,5),a)&&!Has(Get(r,6),a))continue;if((role==L"Admin"||role==L"Teacher"||role==L"Student"||role==L"Registrar")&&Get(r,3)!=role)continue;if(!module.empty()&&!CI(Get(r,5),module))continue;if(!from.empty()&&date.substr(0,10)<from)continue;if(!to.empty()&&date.substr(0,10)>to)continue;ActivityLogRecord x;x.logId=Num(r,0);x.accountId=Get(r,1);x.username=Get(r,2);x.role=Get(r,3);x.action=Get(r,4);x.module=Get(r,5);x.details=Get(r,6);x.createdAt=date;v.push_back(x);}std::sort(v.begin(),v.end(),[newest](auto&a,auto&b){return newest?a.createdAt>b.createdAt:a.createdAt<b.createdAt;});return v;}

bool StudentDatabase::AddGrade(const GradeRecord&r,std::wstring&e){if(!Exists(r.studentId)){e=L"Student ID does not exist in student records.";return false;}if(GradeExists(r.studentId,r.subjectCode,r.semester,r.academicYear)){e=L"A grade entry for this subject and term already exists.";return false;}GradeRecord x=r;x.gradeId=NextId(g.grades);x.createdAt=x.updatedAt=CurrentUtc();Rows n=g.grades;n.push_back(GradeRow(x));if(!Save(L"grades.txt",kGradeHeader,n,e))return false;g.grades.swap(n);return true;}
bool StudentDatabase::UpdateGrade(const GradeRecord&r,std::wstring&e){if(GradeExists(r.studentId,r.subjectCode,r.semester,r.academicYear,r.gradeId)){e=L"Another grade entry for this subject and term already exists.";return false;}Rows n=g.grades;auto i=std::find_if(n.begin(),n.end(),[&](auto&x){return Num(x,0)==r.gradeId;});if(i==n.end()){e=L"Grade record not found.";return false;}GradeRecord x=r;x.createdAt=Get(*i,9);x.updatedAt=CurrentUtc();*i=GradeRow(x);if(!Save(L"grades.txt",kGradeHeader,n,e))return false;g.grades.swap(n);return true;}
bool StudentDatabase::DeleteGrade(int64_t id,std::wstring&e){Rows n=g.grades;auto z=n.size();n.erase(std::remove_if(n.begin(),n.end(),[&](auto&r){return Num(r,0)==id;}),n.end());if(n.size()==z){e=L"Grade record not found.";return false;}if(!Save(L"grades.txt",kGradeHeader,n,e))return false;g.grades.swap(n);return true;}
bool StudentDatabase::GradeExists(const std::wstring&id,const std::wstring&code,const std::wstring&sem,const std::wstring&yr,int64_t exclude)const{for(auto&r:g.grades)if(CI(Get(r,1),id)&&CI(Get(r,3),code)&&Get(r,7)==sem&&Get(r,8)==yr&&Num(r,0)!=exclude)return true;return false;}
std::vector<GradeRecord> StudentDatabase::GetGrades(const std::wstring&id,const std::wstring&sem,const std::wstring&yr)const{std::vector<GradeRecord>v;for(auto&r:g.grades){auto x=Grade(r);if(!CI(x.studentId,id))continue;if(!AllFilter(sem,L"All Semesters")&&x.semester!=sem)continue;if(!AllFilter(yr,L"All Years")&&x.academicYear!=yr)continue;v.push_back(x);}std::sort(v.begin(),v.end(),[](auto&a,auto&b){if(a.academicYear!=b.academicYear)return a.academicYear>b.academicYear;if(a.semester!=b.semester)return a.semester<b.semester;return a.subjectCode<b.subjectCode;});return v;}
const GradeRecord* StudentDatabase::FindGradeById(int64_t id)const{static thread_local GradeRecord x;for(auto&r:g.grades)if(Num(r,0)==id){x=Grade(r);return &x;}return nullptr;}
bool StudentDatabase::HasGrades(const std::wstring&id)const{return std::any_of(g.grades.begin(),g.grades.end(),[&](auto&r){return CI(Get(r,1),id);});}
double StudentDatabase::ComputeGWA(const std::vector<GradeRecord>&v,double&units)const{units=0;double sum=0;for(auto&g:v)if(g.units>0&&g.grade>=1&&g.grade<=5){sum+=g.units*g.grade;units+=g.units;}return units>0.0001?sum/units:0;}

AnalyticsSummary StudentDatabase::GetAnalyticsSummary(const std::wstring&yr,const std::wstring&sem,const std::wstring&course,const std::wstring&level)const{AnalyticsSummary a;auto v=ValidFilteredGrades(yr,sem,course,level);std::set<std::wstring>ids;double weighted=0;for(auto&g:v){ids.insert(ToLower(g.studentId));weighted+=g.grade*g.units;a.totalUnitsEarned+=g.units;}a.totalStudentsWithGrades=(int)ids.size();a.overallAverageGwa=a.totalUnitsEarned?weighted/a.totalUnitsEarned:0;a.totalStudentsComplete=a.totalStudentsWithGrades;for(auto&r:g.students){auto s=Student(r);if(!AllFilter(course,L"All Courses")&&!CI(s.program,course))continue;if(!AllFilter(level,L"All Years")&&!CI(s.yearLevel,level))continue;++a.totalStudentsIncomplete;}a.totalStudentsIncomplete=(std::max)(0,a.totalStudentsIncomplete-a.totalStudentsWithGrades);return a;}
std::vector<GwaBracket> StudentDatabase::GetGwaDistribution(const std::wstring&yr,const std::wstring&sem,const std::wstring&course,const std::wstring&level)const{std::vector<GwaBracket>b={{L"1.00 - 1.49",L"Excellent",0,0},{L"1.50 - 1.99",L"Very Good",0,0},{L"2.00 - 2.49",L"Good",0,0},{L"2.50 - 2.99",L"Satisfactory",0,0},{L"3.00",L"Passed",0,0},{L"> 3.00",L"Failed",0,0}};std::map<std::wstring,std::pair<double,double>>m;for(auto&x:ValidFilteredGrades(yr,sem,course,level)){auto&v=m[ToLower(x.studentId)];v.first+=x.grade*x.units;v.second+=x.units;}for(auto&x:m)if(x.second.second>0){double z=x.second.first/x.second.second;size_t i=z<=1.4999?0:z<=1.9999?1:z<=2.4999?2:z<=2.9999?3:z<=3.0001?4:5;b[i].count++;}int total=(int)m.size();if(total)for(auto&x:b)x.percentage=100.0*x.count/total;return b;}
std::vector<CategoryAverage> StudentDatabase::GetCoursePerformance(const std::wstring&yr,const std::wstring&sem,const std::wstring&level)const{return GroupGwa(ValidFilteredGrades(yr,sem,L"",level),0);}
std::vector<CategoryAverage> StudentDatabase::GetYearLevelPerformance(const std::wstring&yr,const std::wstring&sem,const std::wstring&course)const{return GroupGwa(ValidFilteredGrades(yr,sem,course,L""),1);}
std::vector<CategoryAverage> StudentDatabase::GetSemesterPerformance(const std::wstring&yr,const std::wstring&course,const std::wstring&level)const{return GroupGwa(ValidFilteredGrades(yr,L"",course,level),2);}
std::vector<CategoryAverage> StudentDatabase::GetSubjectPerformance(const std::wstring&yr,const std::wstring&sem,const std::wstring&course,const std::wstring&level)const{return GroupGwa(ValidFilteredGrades(yr,sem,course,level),3);}
std::vector<StudentTermPerformance> StudentDatabase::GetStudentTermHistory(const std::wstring&id)const{std::map<std::pair<std::wstring,std::wstring>,StudentTermPerformance>m;for(auto&r:g.grades){auto x=Grade(r);if(!CI(x.studentId,id)||x.units<=0||x.grade<1||x.grade>5)continue;auto&v=m[{x.academicYear,x.semester}];v.academicYear=x.academicYear;v.semester=x.semester;v.termGwa+=x.grade*x.units;v.termUnits+=x.units;v.subjectCount++;}std::vector<StudentTermPerformance>v;for(auto&i:m){auto x=i.second;if(x.termUnits)x.termGwa/=x.termUnits;v.push_back(x);}return v;}

bool StudentDatabase::AddAttendance(const AttendanceRecord&r,std::wstring&e){if(!Exists(r.studentId)){e=L"Student ID does not exist in student records.";return false;}if(AttendanceExists(r.studentId,r.attendanceDate)){e=L"An attendance record already exists for this student on the selected date.";return false;}AttendanceRecord x=r;x.attendanceId=NextId(g.attendance);x.createdAt=x.updatedAt=CurrentUtc();Rows n=g.attendance;n.push_back(AttendRow(x));if(!Save(L"attendance.txt",kAttendanceHeader,n,e))return false;g.attendance.swap(n);return true;}
bool StudentDatabase::UpdateAttendance(const AttendanceRecord&r,std::wstring&e){if(AttendanceExists(r.studentId,r.attendanceDate,r.attendanceId)){e=L"An attendance record already exists for this student on the selected date.";return false;}Rows n=g.attendance;auto i=std::find_if(n.begin(),n.end(),[&](auto&x){return Num(x,0)==r.attendanceId;});if(i==n.end()){e=L"Attendance record not found.";return false;}AttendanceRecord x=r;x.createdAt=Get(*i,11);x.updatedAt=CurrentUtc();*i=AttendRow(x);if(!Save(L"attendance.txt",kAttendanceHeader,n,e))return false;g.attendance.swap(n);return true;}
bool StudentDatabase::DeleteAttendance(int64_t id,std::wstring&e){Rows n=g.attendance;auto z=n.size();n.erase(std::remove_if(n.begin(),n.end(),[&](auto&r){return Num(r,0)==id;}),n.end());if(n.size()==z){e=L"Attendance record not found.";return false;}if(!Save(L"attendance.txt",kAttendanceHeader,n,e))return false;g.attendance.swap(n);return true;}
bool StudentDatabase::AttendanceExists(const std::wstring&id,const std::wstring&date,int64_t exclude)const{return std::any_of(g.attendance.begin(),g.attendance.end(),[&](auto&r){return CI(Get(r,1),id)&&Get(r,6)==date&&Num(r,0)!=exclude;});}
std::vector<AttendanceRecord> StudentDatabase::GetAttendance(const std::wstring&id,const std::wstring&date,const std::wstring&course,const std::wstring&level,const std::wstring&status,const std::wstring&search)const{std::vector<AttendanceRecord>v;for(auto&r:g.attendance){auto x=Attend(r);if(!id.empty()&&!CI(x.studentId,id))continue;if(!date.empty()&&x.attendanceDate!=date)continue;if(!course.empty()&&!Has(x.course,course))continue;if(!level.empty()&&!Has(x.yearLevel,level))continue;if(!status.empty()&&!CI(x.status,status))continue;if(!search.empty()&&!Has(x.studentId,search)&&!Has(x.studentName,search))continue;v.push_back(x);}std::sort(v.begin(),v.end(),[](auto&a,auto&b){if(a.attendanceDate!=b.attendanceDate)return a.attendanceDate>b.attendanceDate;return ToLower(a.studentName)<ToLower(b.studentName);});return v;}
const AttendanceRecord* StudentDatabase::FindAttendanceById(int64_t id)const{static thread_local AttendanceRecord x;if(id==0)return nullptr;for(auto&r:g.attendance)if(Num(r,0)==id){x=Attend(r);return &x;}return nullptr;}
AttendanceSummary StudentDatabase::GetAttendanceSummary(const std::wstring&id,const std::wstring&from,const std::wstring&to)const{AttendanceSummary x;for(auto&r:g.attendance){if(!id.empty()&&!CI(Get(r,1),id))continue;auto d=Get(r,6);if(!from.empty()&&d<from)continue;if(!to.empty()&&d>to)continue;auto s=Get(r,9);if(s==L"Present")++x.presentDays;else if(s==L"Late")++x.lateDays;else if(s==L"Absent")++x.absentDays;else if(s==L"Excused")++x.excusedDays;}int n=x.presentDays+x.lateDays+x.absentDays+x.excusedDays;if(n)x.attendancePct=100.0*(x.presentDays+x.lateDays)/n;return x;}

// -------------------------------------------------------------------------
// Phase 12: Teacher Management, Assignments, and Requests
// -------------------------------------------------------------------------
std::vector<TeacherProfileRecord> StudentDatabase::LoadAllTeachers() const
{
    std::vector<TeacherProfileRecord> out;
    for (const auto& r : g.teachers)
    {
        TeacherProfileRecord t;
        t.teacherId = Get(r, 0);
        t.fullName = Get(r, 1);
        t.email = Get(r, 2);
        t.contactNumber = Get(r, 3);
        t.department = Get(r, 4);
        t.status = Get(r, 5);
        t.createdAt = Get(r, 6);
        t.employeeId = Get(r, 7);
        t.specialization = Get(r, 8);
        out.push_back(t);
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return ToLower(a.fullName) < ToLower(b.fullName); });
    return out;
}

const TeacherProfileRecord* StudentDatabase::FindTeacherById(const std::wstring& teacherId) const
{
    static thread_local TeacherProfileRecord t;
    for (const auto& r : g.teachers)
    {
        if (CI(Get(r, 0), teacherId))
        {
            t.teacherId = Get(r, 0);
            t.fullName = Get(r, 1);
            t.email = Get(r, 2);
            t.contactNumber = Get(r, 3);
            t.department = Get(r, 4);
            t.status = Get(r, 5);
            t.createdAt = Get(r, 6);
            t.employeeId = Get(r, 7);
            t.specialization = Get(r, 8);
            return &t;
        }
    }
    return nullptr;
}

bool StudentDatabase::AddOrUpdateTeacher(const TeacherProfileRecord& teacher, std::wstring& error)
{
    if (teacher.teacherId.empty() || teacher.fullName.empty())
    {
        error = L"Teacher ID and Full Name are required.";
        return false;
    }
    Rows next = g.teachers;
    auto it = std::find_if(next.begin(), next.end(), [&](const Row& r) { return CI(Get(r, 0), teacher.teacherId); });
    Row row{ teacher.teacherId, teacher.fullName, teacher.email, teacher.contactNumber, teacher.department, teacher.status.empty() ? L"Active" : teacher.status, teacher.createdAt.empty() ? CurrentUtc() : teacher.createdAt, teacher.employeeId, teacher.specialization };
    if (it == next.end()) next.push_back(row);
    else *it = row;
    if (!Save(L"teacher_accounts.txt", kTeacherHeader, next, error)) return false;
    g.teachers.swap(next);
    return true;
}

bool StudentDatabase::DeleteTeacher(const std::wstring& teacherId, std::wstring& error)
{
    Rows next = g.teachers;
    auto origSize = next.size();
    next.erase(std::remove_if(next.begin(), next.end(), [&](const Row& r) { return CI(Get(r, 0), teacherId); }), next.end());
    if (next.size() == origSize) { error = L"Teacher not found."; return false; }
    if (!Save(L"teacher_accounts.txt", kTeacherHeader, next, error)) return false;
    g.teachers.swap(next);

    // Also remove associated assignments
    Rows nextAss = g.assignments;
    nextAss.erase(std::remove_if(nextAss.begin(), nextAss.end(), [&](const Row& r) { return CI(Get(r, 1), teacherId); }), nextAss.end());
    Save(L"teacher_assignments.txt", kAssignmentHeader, nextAss, error);
    g.assignments.swap(nextAss);
    return true;
}

std::vector<TeacherAssignmentRecord> StudentDatabase::GetTeacherAssignments(const std::wstring& teacherId) const
{
    std::vector<TeacherAssignmentRecord> out;
    for (const auto& r : g.assignments)
    {
        if (teacherId.empty() || CI(Get(r, 1), teacherId))
        {
            TeacherAssignmentRecord a;
            a.assignmentId = Num(r, 0);
            a.teacherId = Get(r, 1);
            a.subjectCode = Get(r, 2);
            a.section = Get(r, 3);
            a.academicYear = Get(r, 4);
            a.semester = Get(r, 5);
            a.createdAt = Get(r, 6);
            out.push_back(a);
        }
    }
    return out;
}

bool StudentDatabase::AddTeacherAssignment(TeacherAssignmentRecord& assignment, std::wstring& error)
{
    if (assignment.teacherId.empty() || assignment.subjectCode.empty() || assignment.section.empty())
    {
        error = L"Teacher, Subject Code, and Section are required.";
        return false;
    }
    for (const auto& r : g.assignments)
    {
        if (CI(Get(r, 1), assignment.teacherId) && CI(Get(r, 2), assignment.subjectCode) &&
            CI(Get(r, 3), assignment.section) && CI(Get(r, 4), assignment.academicYear) &&
            CI(Get(r, 5), assignment.semester))
        {
            error = L"This assignment already exists for this teacher.";
            return false;
        }
    }
    assignment.assignmentId = NextId(g.assignments);
    assignment.createdAt = CurrentUtc();
    Rows next = g.assignments;
    next.push_back({ N(assignment.assignmentId), assignment.teacherId, assignment.subjectCode, assignment.section, assignment.academicYear, assignment.semester, assignment.createdAt });
    if (!Save(L"teacher_assignments.txt", kAssignmentHeader, next, error)) return false;
    g.assignments.swap(next);
    return true;
}

bool StudentDatabase::UpdateTeacherAssignment(const TeacherAssignmentRecord& assignment, std::wstring& error)
{
    if (assignment.assignmentId <= 0 || assignment.teacherId.empty() || assignment.subjectCode.empty() || assignment.section.empty())
    {
        error = L"Assignment ID, Teacher, Subject Code, and Section are required.";
        return false;
    }
    for (const auto& r : g.assignments)
    {
        if (Num(r, 0) != assignment.assignmentId &&
            CI(Get(r, 1), assignment.teacherId) && CI(Get(r, 2), assignment.subjectCode) &&
            CI(Get(r, 3), assignment.section) && CI(Get(r, 4), assignment.academicYear) &&
            CI(Get(r, 5), assignment.semester))
        {
            error = L"Another assignment with the same subject, section, academic year, and semester already exists.";
            return false;
        }
    }
    Rows next = g.assignments;
    auto it = std::find_if(next.begin(), next.end(), [&](const Row& r) { return Num(r, 0) == assignment.assignmentId; });
    if (it == next.end()) { error = L"Assignment not found."; return false; }
    std::wstring created = Get(*it, 6).empty() ? CurrentUtc() : Get(*it, 6);
    *it = { N(assignment.assignmentId), assignment.teacherId, assignment.subjectCode, assignment.section, assignment.academicYear, assignment.semester, created };
    if (!Save(L"teacher_assignments.txt", kAssignmentHeader, next, error)) return false;
    g.assignments.swap(next);
    return true;
}

bool StudentDatabase::DeleteTeacherAssignment(int64_t assignmentId, std::wstring& error)
{
    Rows next = g.assignments;
    auto origSize = next.size();
    next.erase(std::remove_if(next.begin(), next.end(), [&](const Row& r) { return Num(r, 0) == assignmentId; }), next.end());
    if (next.size() == origSize) { error = L"Assignment not found."; return false; }
    if (!Save(L"teacher_assignments.txt", kAssignmentHeader, next, error)) return false;
    g.assignments.swap(next);
    return true;
}

bool StudentDatabase::IsTeacherAssigned(const std::wstring& teacherId, const std::wstring& subjectCode, const std::wstring& section) const
{
    for (const auto& r : g.assignments)
    {
        if (CI(Get(r, 1), teacherId))
        {
            bool subjMatch = subjectCode.empty() || CI(Get(r, 2), subjectCode);
            bool secMatch = section.empty() || CI(Get(r, 3), section);
            if (subjMatch && secMatch) return true;
        }
    }
    return false;
}

std::vector<TeacherRequestRecord> StudentDatabase::GetTeacherRequests(const std::wstring& teacherId, const std::wstring& status) const
{
    std::vector<TeacherRequestRecord> out;
    for (const auto& r : g.requests)
    {
        if (!teacherId.empty() && !CI(Get(r, 1), teacherId)) continue;
        if (!status.empty() && !CI(Get(r, 9), status)) continue;

        TeacherRequestRecord req;
        req.requestId = Num(r, 0);
        req.teacherId = Get(r, 1);
        req.teacherName = Get(r, 2);
        req.studentId = Get(r, 3);
        req.subjectCode = Get(r, 4);
        req.requestType = Get(r, 5);
        req.originalValues = Get(r, 6);
        req.proposedValues = Get(r, 7);
        req.reason = Get(r, 8);
        req.status = Get(r, 9);
        req.submittedAt = Get(r, 10);
        req.reviewedBy = Get(r, 11);
        req.reviewedAt = Get(r, 12);
        req.adminRemarks = Get(r, 13);
        out.push_back(req);
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.requestId > b.requestId; });
    return out;
}

const TeacherRequestRecord* StudentDatabase::FindRequestById(int64_t requestId) const
{
    static thread_local TeacherRequestRecord req;
    for (const auto& r : g.requests)
    {
        if (Num(r, 0) == requestId)
        {
            req.requestId = Num(r, 0);
            req.teacherId = Get(r, 1);
            req.teacherName = Get(r, 2);
            req.studentId = Get(r, 3);
            req.subjectCode = Get(r, 4);
            req.requestType = Get(r, 5);
            req.originalValues = Get(r, 6);
            req.proposedValues = Get(r, 7);
            req.reason = Get(r, 8);
            req.status = Get(r, 9);
            req.submittedAt = Get(r, 10);
            req.reviewedBy = Get(r, 11);
            req.reviewedAt = Get(r, 12);
            req.adminRemarks = Get(r, 13);
            return &req;
        }
    }
    return nullptr;
}

bool StudentDatabase::AddTeacherRequest(TeacherRequestRecord& request, std::wstring& error)
{
    if (request.teacherId.empty() || request.studentId.empty() || request.proposedValues.empty() || request.reason.empty())
    {
        error = L"Teacher, Student, Proposed Changes, and Reason are required.";
        return false;
    }
    request.requestId = NextId(g.requests);
    request.status = L"Pending";
    request.submittedAt = CurrentUtc();
    Rows next = g.requests;
    next.push_back({
        N(request.requestId), request.teacherId, request.teacherName, request.studentId,
        request.subjectCode, request.requestType, request.originalValues, request.proposedValues,
        request.reason, request.status, request.submittedAt, L"", L"", L""
    });
    if (!Save(L"teacher_requests.txt", kRequestHeader, next, error)) return false;
    g.requests.swap(next);
    return true;
}

bool StudentDatabase::ReviewTeacherRequest(int64_t requestId, bool approve, const std::wstring& adminId, const std::wstring& remarks, std::wstring& error)
{
    Rows next = g.requests;
    auto it = std::find_if(next.begin(), next.end(), [&](const Row& r) { return Num(r, 0) == requestId; });
    if (it == next.end())
    {
        error = L"Request record not found.";
        return false;
    }
    if (Get(*it, 9) != L"Pending")
    {
        error = L"Request has already been reviewed.";
        return false;
    }

    if (approve)
    {
        std::wstring type = Get(*it, 5);
        std::wstring studentId = Get(*it, 3);
        std::wstring subj = Get(*it, 4);
        std::wstring proposed = Get(*it, 7);

        // Apply change to official record
        if (type == L"Grade Change" || type == L"New Grade")
        {
            double newG = 0.0;
            try {
                size_t p = proposed.find(L"Grade:");
                if (p != std::wstring::npos) newG = std::stod(proposed.substr(p + 6));
                else newG = std::stod(proposed);
            } catch (...) {}

            auto grades = GetGrades(studentId);
            auto git = std::find_if(grades.begin(), grades.end(), [&](const GradeRecord& gr) {
                return CI(gr.subjectCode, subj);
            });
            if (git != grades.end())
            {
                GradeRecord gr = *git;
                if (newG >= 1.0 && newG <= 5.0) gr.grade = newG;
                UpdateGrade(gr, error);
            }
            else if (newG >= 1.0 && newG <= 5.0)
            {
                GradeRecord newGr;
                newGr.studentId = studentId;
                const auto* stRec = FindById(studentId);
                newGr.studentName = stRec ? stRec->fullName : studentId;
                newGr.subjectCode = subj;
                newGr.subjectName = subj;
                newGr.units = 3.0;
                newGr.grade = newG;
                newGr.semester = L"1st Semester";
                newGr.academicYear = L"2025-2026";
                AddGrade(newGr, error);
            }
        }
        else if (type == L"Attendance Correction")
        {
            // proposed format: Date: YYYY-MM-DD | Status: Present
            size_t dp = proposed.find(L"Date:");
            size_t sp = proposed.find(L"Status:");
            if (dp != std::wstring::npos && sp != std::wstring::npos)
            {
                std::wstring dt = proposed.substr(dp + 5, 10);
                std::wstring st = proposed.substr(sp + 7);
                while (!st.empty() && st.front() == L' ') st.erase(st.begin());
                while (!st.empty() && st.back() == L' ') st.pop_back();

                auto attends = GetAttendance(studentId, dt);
                if (!attends.empty())
                {
                    AttendanceRecord ar = attends[0];
                    ar.status = st;
                    UpdateAttendance(ar, error);
                }
            }
        }

        (*it)[9] = L"Approved";
    }
    else
    {
        (*it)[9] = L"Rejected";
    }

    (*it)[11] = adminId;
    (*it)[12] = CurrentUtc();
    (*it)[13] = remarks;

    if (!Save(L"teacher_requests.txt", kRequestHeader, next, error)) return false;
    g.requests.swap(next);
    return true;
}

bool StudentDatabase::AddDocumentRequest(DocumentRequestRecord& request, const Account& actor, std::wstring& error)
{
    error.clear();
    if (!g.open) { error = L"Text storage is not open."; return false; }
    std::wstring studentId, studentName;
    if (!StudentActor(actor, studentId, studentName, error)) return false;
    if (!ValidDocumentType(request.documentType) || request.purpose.empty() ||
        std::all_of(request.purpose.begin(), request.purpose.end(), [](wchar_t character) { return iswspace(character) != 0; }) || !Fits(request.purpose, 2000) ||
        request.remarks.size() > 2000 || (!request.requestDate.empty() && !IsValidDate(request.requestDate)))
    { error = L"Choose a supported document type, enter a purpose, and provide valid request details."; return false; }
    if (std::any_of(g.documentRequests.begin(), g.documentRequests.end(), [&](const Row& row) {
        return CI(Get(row, 1), studentId) && CI(Get(row, 3), request.documentType) && OneOf(Get(row, 6), {L"Pending",L"Processing",L"Ready for Release"}); }))
    { error = L"An active request for this document type already exists."; return false; }
    request.requestId = UniqueTextId(g.documentRequests);
    if (request.requestId.empty()) { error = L"Could not generate a unique document request ID."; return false; }
    request.studentId = studentId; request.studentName = studentName;
    request.requestDate = request.requestDate.empty() ? CurrentDateIso() : request.requestDate;
    request.status = L"Pending"; request.submittedAt = request.updatedAt = CurrentUtc();
    request.processedBy.clear(); request.processedAt.clear(); request.releasedAt.clear();
    Rows next = g.documentRequests; next.push_back(DocumentRequestRow(request));
    if (!Save(L"document_requests.txt", kDocumentRequestHeader, next, error)) return false;
    g.documentRequests.swap(next); return true;
}

bool StudentDatabase::UpdateDocumentRequest(const DocumentRequestRecord& request, const Account& actor, std::wstring& error)
{
    error.clear(); if (!g.open) { error = L"Text storage is not open."; return false; }
    if (!ValidDocumentProcessor(actor, error)) return false;
    if (request.requestId.empty() || !ValidDocumentStatus(request.status) || request.remarks.size() > 2000)
    { error = L"A valid request ID, status, and remarks are required."; return false; }
    if (CI(request.status, L"Rejected") && std::all_of(request.remarks.begin(), request.remarks.end(), [](wchar_t character) { return iswspace(character) != 0; }))
    { error = L"An explanation in administrator remarks is required before rejecting a document request."; return false; }
    Rows next = g.documentRequests;
    auto it = std::find_if(next.begin(), next.end(), [&](const Row& row) { return CI(Get(row, 0), request.requestId); });
    if (it == next.end()) { error = L"Document request not found."; return false; }
    const std::wstring oldStatus = Get(*it, 6), newStatus = request.status;
    bool transition = CI(oldStatus, newStatus) ||
        (CI(oldStatus,L"Pending") && OneOf(newStatus,{L"Processing",L"Rejected"})) ||
        (CI(oldStatus,L"Processing") && OneOf(newStatus,{L"Ready for Release",L"Rejected"})) ||
        (CI(oldStatus,L"Ready for Release") && OneOf(newStatus,{L"Released",L"Rejected"}));
    if (!transition) { error = L"That document request status transition is not allowed."; return false; }
    (*it)[6] = newStatus; (*it)[7] = request.remarks; (*it)[9] = CurrentUtc();
    if (!CI(oldStatus, newStatus)) { (*it)[10] = actor.accountId; (*it)[11] = CurrentUtc(); }
    if (CI(newStatus, L"Released") && Get(*it, 12).empty()) (*it)[12] = CurrentUtc();
    if (!Save(L"document_requests.txt", kDocumentRequestHeader, next, error)) return false;
    g.documentRequests.swap(next); return true;
}

std::vector<DocumentRequestRecord> StudentDatabase::GetDocumentRequests(const Account& actor, std::wstring& error) const
{
    error.clear(); std::vector<DocumentRequestRecord> result;
    if (!g.open) { error = L"Text storage is not open."; return result; }
    std::wstring studentId, name; const bool admin = actor.active && !actor.accountId.empty() && (actor.role == Role::Admin || actor.role == Role::Registrar);
    if (!admin && !StudentActor(actor, studentId, name, error)) return result;
    for (const auto& row : g.documentRequests) if (admin || CI(Get(row, 1), studentId)) result.push_back(DocumentRequest(row));
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.submittedAt > b.submittedAt; });
    return result;
}

const DocumentRequestRecord* StudentDatabase::FindDocumentRequest(const std::wstring& requestId, const Account& actor, std::wstring& error) const
{
    static thread_local DocumentRequestRecord result;
    error.clear(); if (!g.open) { error = L"Text storage is not open."; return nullptr; }
    std::wstring studentId, name; const bool admin = actor.active && !actor.accountId.empty() && (actor.role == Role::Admin || actor.role == Role::Registrar);
    if (!admin && !StudentActor(actor, studentId, name, error)) return nullptr;
    auto it = std::find_if(g.documentRequests.begin(), g.documentRequests.end(), [&](const Row& row) { return CI(Get(row, 0), requestId) && (admin || CI(Get(row, 1), studentId)); });
    if (it == g.documentRequests.end()) { error = L"Document request not found."; return nullptr; }
    result = DocumentRequest(*it); return &result;
}

bool StudentDatabase::AddLostFoundItem(LostFoundRecord& item, const Account& actor, std::wstring& error)
{
    error.clear(); if (!g.open) { error = L"Text storage is not open."; return false; }
    std::wstring studentId, studentName; if (!StudentActor(actor, studentId, studentName, error)) return false;
    if (item.itemName.empty() || item.itemName.size() > 160 || !ValidLostFoundCategory(item.category) ||
        item.description.empty() || item.description.size() > 3000 || !OneOf(item.reportType,{L"Lost",L"Found"}) ||
        item.location.empty() || item.location.size() > 240 || !IsValidDate(item.incidentDate) || item.imagePath.size() > 2048)
    { error = L"Complete the item name, supported category, description, report type, location, and valid incident date."; return false; }
    item.itemId = UniqueTextId(g.lostFoundItems);
    if (item.itemId.empty()) { error = L"Could not generate a unique lost-and-found item ID."; return false; }
    item.reportedBy = studentId; item.reporterName = studentName; item.status = L"Reported";
    item.createdAt = item.updatedAt = CurrentUtc(); item.resolvedAt.clear();
    Rows next = g.lostFoundItems; next.push_back(LostFoundRow(item));
    if (!Save(L"lost_found_items.txt", kLostFoundHeader, next, error)) return false;
    g.lostFoundItems.swap(next); return true;
}

bool StudentDatabase::UpdateLostFoundItem(const LostFoundRecord& item, const Account& actor, std::wstring& error)
{
    error.clear(); if (!g.open) { error = L"Text storage is not open."; return false; }
    if (!ValidAdminActor(actor, error)) return false;
    if (item.itemId.empty() || item.itemName.empty() || item.itemName.size() > 160 || !ValidLostFoundCategory(item.category) ||
        item.description.empty() || item.description.size() > 3000 || item.location.empty() || item.location.size() > 240 ||
        !IsValidDate(item.incidentDate) || item.imagePath.size() > 2048 || !ValidLostFoundStatus(item.status))
    { error = L"The lost-and-found item contains invalid or incomplete fields."; return false; }
    Rows next = g.lostFoundItems;
    auto it = std::find_if(next.begin(), next.end(), [&](const Row& row) { return CI(Get(row, 0), item.itemId); });
    if (it == next.end()) { error = L"Lost-and-found item not found."; return false; }
    if (CI(item.reportType,L"Lost") && OneOf(item.status,{L"Available",L"Claim Pending",L"Claimed"}))
    { error = L"Only a found-item report can be available or claimed."; return false; }
    if (CI(item.status,L"Claimed") && std::none_of(g.lostFoundClaims.begin(),g.lostFoundClaims.end(),[&](const Row& claim){return CI(Get(claim,1),item.itemId)&&CI(Get(claim,6),L"Approved");}))
    { error = L"An item can be marked Claimed only after an administrator approves a claim."; return false; }
    if (OneOf(item.status,{L"Resolved",L"Archived"}) && std::any_of(g.lostFoundClaims.begin(),g.lostFoundClaims.end(),[&](const Row& claim){return CI(Get(claim,1),item.itemId)&&CI(Get(claim,6),L"Pending");}))
    { error = L"Review or reject all pending claims before resolving or archiving this item."; return false; }
    const auto oldStatus = Get(*it, 10);
    bool transition = CI(oldStatus,item.status) ||
        (CI(oldStatus,L"Reported") && OneOf(item.status,{L"Under Review",L"Available",L"Resolved",L"Archived"})) ||
        (CI(oldStatus,L"Under Review") && OneOf(item.status,{L"Available",L"Claim Pending",L"Resolved",L"Archived"})) ||
        (CI(oldStatus,L"Available") && OneOf(item.status,{L"Under Review",L"Claim Pending",L"Resolved",L"Archived"})) ||
        (CI(oldStatus,L"Claim Pending") && OneOf(item.status,{L"Available",L"Claimed",L"Resolved",L"Archived"})) ||
        (CI(oldStatus,L"Claimed") && OneOf(item.status,{L"Resolved",L"Archived"})) ||
        (CI(oldStatus,L"Resolved") && CI(item.status,L"Archived")) ||
        (CI(oldStatus,L"Open") && OneOf(item.status,{L"Under Review",L"Available",L"Claim Pending",L"Resolved",L"Archived",L"Closed"})) ||
        (CI(oldStatus,L"Claim Pending") && CI(item.status,L"Open")) ||
        (CI(oldStatus,L"Resolved") && CI(item.status,L"Closed"));
    if (!transition) { error = L"That lost-and-found status transition is not allowed."; return false; }
    (*it)[3]=item.itemName; (*it)[4]=item.category; (*it)[5]=item.description; (*it)[7]=item.location;
    (*it)[8]=item.incidentDate; (*it)[9]=item.imagePath; (*it)[10]=item.status; (*it)[12]=CurrentUtc();
    if (OneOf(item.status,{L"Resolved",L"Archived",L"Closed"}) && Get(*it,13).empty()) (*it)[13]=CurrentUtc();
    if (!OneOf(item.status,{L"Resolved",L"Archived",L"Closed"})) (*it)[13].clear();
    if (!Save(L"lost_found_items.txt", kLostFoundHeader, next, error)) return false;
    g.lostFoundItems.swap(next); return true;
}

std::vector<LostFoundRecord> StudentDatabase::GetLostFoundItems(const Account& actor, std::wstring& error) const
{
    error.clear(); std::vector<LostFoundRecord> result;
    if (!g.open) { error = L"Text storage is not open."; return result; }
    const bool validActor = actor.active && !actor.accountId.empty() && (actor.role == Role::Admin || actor.role == Role::Student);
    if (!validActor) { error = L"An active administrator or student account is required."; return result; }
    if (actor.role == Role::Student) { std::wstring id,name; if (!StudentActor(actor,id,name,error)) return result; }
    for (const auto& row : g.lostFoundItems) result.push_back(LostFound(row));
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.createdAt > b.createdAt; });
    return result;
}

const LostFoundRecord* StudentDatabase::FindLostFoundItem(const std::wstring& itemId, const Account& actor, std::wstring& error) const
{
    static thread_local LostFoundRecord result;
    error.clear(); if (!g.open) { error = L"Text storage is not open."; return nullptr; }
    if (!actor.active || actor.accountId.empty() || (actor.role != Role::Admin && actor.role != Role::Student))
    { error = L"An active administrator or student account is required."; return nullptr; }
    if (actor.role == Role::Student) { std::wstring id,name; if (!StudentActor(actor,id,name,error)) return nullptr; }
    auto it = std::find_if(g.lostFoundItems.begin(), g.lostFoundItems.end(), [&](const Row& row) { return CI(Get(row,0),itemId); });
    if (it == g.lostFoundItems.end()) { error = L"Lost-and-found item not found."; return nullptr; }
    result = LostFound(*it); return &result;
}

bool StudentDatabase::AddLostFoundClaim(LostFoundClaimRecord& claim, const Account& actor, std::wstring& error)
{
    error.clear(); if (!g.open) { error = L"Text storage is not open."; return false; }
    std::wstring studentId, studentName; if (!StudentActor(actor,studentId,studentName,error)) return false;
    if (claim.itemId.empty() || claim.claimDescription.empty() || claim.claimDescription.size() > 2000 || claim.verificationRemarks.size() > 2000)
    { error = L"Select an item and enter a claim description."; return false; }
    auto item = std::find_if(g.lostFoundItems.begin(),g.lostFoundItems.end(),[&](const Row& row){return CI(Get(row,0),claim.itemId);});
    if (item == g.lostFoundItems.end() || !CI(Get(*item,6),L"Found") || !OneOf(Get(*item,10),{L"Reported",L"Under Review",L"Available",L"Claim Pending",L"Open"}))
    { error = L"This item is not available to claim."; return false; }
    if (CI(Get(*item,1),studentId)) { error = L"You cannot claim an item you reported."; return false; }
    if (std::any_of(g.lostFoundClaims.begin(),g.lostFoundClaims.end(),[&](const Row& row){return CI(Get(row,1),claim.itemId)&&CI(Get(row,2),studentId)&&CI(Get(row,6),L"Pending");}))
    { error = L"You already have a pending claim for this item."; return false; }
    claim.claimId=UniqueTextId(g.lostFoundClaims); if(claim.claimId.empty()){error=L"Could not generate a unique claim ID.";return false;}
    claim.claimantStudentId=studentId;claim.claimantName=studentName;claim.status=L"Pending";claim.submittedAt=CurrentUtc();claim.reviewedAt.clear();claim.reviewedBy.clear();
    Rows next=g.lostFoundClaims;next.push_back(LostFoundClaimRow(claim));
    Rows nextItems=g.lostFoundItems;
    auto itemCopy=std::find_if(nextItems.begin(),nextItems.end(),[&](const Row& row){return CI(Get(row,0),claim.itemId);});
    if(itemCopy!=nextItems.end()&&OneOf(Get(*itemCopy,10),{L"Reported",L"Under Review",L"Available",L"Open"})){(*itemCopy)[10]=L"Claim Pending";(*itemCopy)[12]=CurrentUtc();}
    if(!Save(L"lost_found_claims.txt",kLostFoundClaimHeader,next,error))return false;
    if(itemCopy!=nextItems.end())
    {
        std::wstring itemError;
        if(!Save(L"lost_found_items.txt",kLostFoundHeader,nextItems,itemError))
        {
            std::wstring rollbackError;
            error=L"Could not update the item status after saving the claim: "+itemError;
            if(!Save(L"lost_found_claims.txt",kLostFoundClaimHeader,g.lostFoundClaims,rollbackError))error+=L" Claim rollback also failed: "+rollbackError;
            return false;
        }
    }
    g.lostFoundClaims.swap(next);g.lostFoundItems.swap(nextItems);return true;
}

bool StudentDatabase::UpdateLostFoundClaim(const LostFoundClaimRecord& claim, const Account& actor, std::wstring& error)
{
    error.clear();if(!g.open){error=L"Text storage is not open.";return false;}if(!ValidAdminActor(actor,error))return false;
    if(claim.claimId.empty()||!OneOf(claim.status,{L"Approved",L"Rejected"})||claim.verificationRemarks.size()>2000||(CI(claim.status,L"Rejected")&&claim.verificationRemarks.empty()))
    {error=L"A valid claim ID, review status, and verification remarks are required.";return false;}
    Rows next=g.lostFoundClaims;auto it=std::find_if(next.begin(),next.end(),[&](const Row& row){return CI(Get(row,0),claim.claimId);});
    if(it==next.end()){error=L"Lost-and-found claim not found.";return false;}if(!CI(Get(*it,6),L"Pending")){error=L"This claim has already been reviewed.";return false;}
    auto item=std::find_if(g.lostFoundItems.begin(),g.lostFoundItems.end(),[&](const Row& row){return CI(Get(row,0),Get(*it,1));});
    if(item==g.lostFoundItems.end()||OneOf(Get(*item,10),{L"Resolved",L"Closed"})){error=L"The related item is no longer available for review.";return false;}
    if(CI(claim.status,L"Approved")&&CI(Get(*item,1),claim.claimantStudentId)){error=L"An item reporter cannot approve their own claim.";return false;}
    if(CI(claim.status,L"Approved")&&std::any_of(g.lostFoundClaims.begin(),g.lostFoundClaims.end(),[&](const Row& row){return !CI(Get(row,0),claim.claimId)&&CI(Get(row,1),Get(*it,1))&&CI(Get(row,6),L"Approved");}))
    {error=L"Another claim for this item has already been approved.";return false;}
    (*it)[5]=claim.verificationRemarks;(*it)[6]=claim.status;(*it)[8]=CurrentUtc();(*it)[9]=actor.accountId;
    Rows nextItems=g.lostFoundItems;
    auto itemCopy=std::find_if(nextItems.begin(),nextItems.end(),[&](const Row& row){return CI(Get(row,0),Get(*it,1));});
    if(itemCopy!=nextItems.end())
    {
        if(CI(claim.status,L"Approved")){(*itemCopy)[10]=L"Claimed";(*itemCopy)[12]=CurrentUtc();}
        else
        {
            const bool otherPending=std::any_of(next.begin(),next.end(),[&](const Row& row){return !CI(Get(row,0),claim.claimId)&&CI(Get(row,1),Get(*it,1))&&CI(Get(row,6),L"Pending");});
            if(!otherPending&&CI(Get(*itemCopy,10),L"Claim Pending")){(*itemCopy)[10]=L"Available";(*itemCopy)[12]=CurrentUtc();}
        }
    }
    if(!Save(L"lost_found_claims.txt",kLostFoundClaimHeader,next,error))return false;
    if(itemCopy!=nextItems.end())
    {
        std::wstring itemError;
        if(!Save(L"lost_found_items.txt",kLostFoundHeader,nextItems,itemError))
        {
            std::wstring rollbackError;
            error=L"Could not update the item status after reviewing the claim: "+itemError;
            if(!Save(L"lost_found_claims.txt",kLostFoundClaimHeader,g.lostFoundClaims,rollbackError))error+=L" Claim rollback also failed: "+rollbackError;
            return false;
        }
    }
    g.lostFoundClaims.swap(next);g.lostFoundItems.swap(nextItems);return true;
}

std::vector<LostFoundClaimRecord> StudentDatabase::GetLostFoundClaims(const Account& actor, std::wstring& error) const
{
    error.clear();std::vector<LostFoundClaimRecord> result;if(!g.open){error=L"Text storage is not open.";return result;}
    const bool admin=actor.active&&!actor.accountId.empty()&&actor.role==Role::Admin;std::wstring studentId,name;
    if(!admin&&!StudentActor(actor,studentId,name,error))return result;
    for(const auto& row:g.lostFoundClaims)if(admin||CI(Get(row,2),studentId))result.push_back(LostFoundClaim(row));
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.submittedAt>b.submittedAt;});return result;
}

} // namespace dfcamclp

