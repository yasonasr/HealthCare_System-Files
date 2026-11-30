// Automated tests for the Healthcare System (IS321 Assignment 1)
// Build & run from the project folder (the one containing data/ and indexes/):
//     g++ -std=c++11 tests.cpp -o tests
//     .\tests
// WARNING: it deletes data/*.dat and indexes/*.dat at start (fresh state).
#include "include/RecordStructures.h"
#include "include/FileManager.h"
#include "include/DoctorsManager.h"
#include "include/AppointmentsManager.h"
#include "include/PrimaryIndex.h"
#include "include/SecondaryIndex.h"
#include "include/Operations.h"
#include "include/QueryEngine.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdio>
using namespace std;

#include "src/Utils.cpp"
#include "src/FileManager.cpp"
#include "src/LinkedList.cpp"
#include "src/PrimaryIndex.cpp"
#include "src/SecondaryIndex.cpp"
#include "src/IndexStorage.cpp"
#include "src/DoctorsManager.cpp"
#include "src/AppointmentsManager.cpp"
#include "src/Operations.cpp"
#include "src/QueryEngine.cpp"

static int passed = 0, failed = 0;
#define CHECK(name, cond) do { if (cond) { ++passed; cout << "[PASS] " << name << "\n"; } \
                               else { ++failed; cout << "[FAIL] " << name << "   <-- line " << __LINE__ << "\n"; } } while (0)

static long fsize(const string& f) { ifstream in(f.c_str(), ios::binary | ios::ate); return in ? (long)in.tellg() : -1; }
static char first_byte_at(const string& f, int off) { char c = 0; read_record(f, off, &c, 1); return c; }

// runs a query and returns what it printed (cout is redirected meanwhile)
static string query(const string& q) {
    ostringstream cap; streambuf* old = cout.rdbuf(cap.rdbuf());
    run_query(q);
    cout.rdbuf(old);
    return cap.str();
}
// runs f() silently (hides the program's own warning/error messages)
template <typename F> static bool quiet(F f) {
    ostringstream cap; streambuf* old = cout.rdbuf(cap.rdbuf());
    bool r = f();
    cout.rdbuf(old);
    return r;
}
static bool has(const string& s, const string& part) { return s.find(part) != string::npos; }
static bool sorted_asc(const PrimaryIndex& p) { for (size_t i = 1; i < p.size(); ++i) if (!(p[i-1].key < p[i].key)) return false; return true; }
static bool sorted_asc(const SecondaryIndex& p) { for (size_t i = 1; i < p.size(); ++i) if (!(p[i-1].key < p[i].key)) return false; return true; }

int main() {
    remove(DOCTORS_FILE.c_str()); remove(APPOINTMENTS_FILE.c_str()); remove(LINKS_FILE.c_str());

    cout << "\n--- 1. Files & header ---\n";
    CHECK("create files", create_doctors_file() && create_appointments_file());
    CHECK("empty file = 4 bytes (header only)", fsize(DOCTORS_FILE) == 4 && fsize(APPOINTMENTS_FILE) == 4);
    CHECK("header = -1 initially", read_header(DOCTORS_FILE) == -1 && read_header(APPOINTMENTS_FILE) == -1);
    CHECK("record sizes 95 / 60", DOCTOR_RECORD_SIZE == 95 && APPT_RECORD_SIZE == 60);
    CHECK("Specialty=20, Address=30", DOC_SPEC_SIZE == 20 && DOC_ADDR_SIZE == 30);
    build_doctors_primary(); build_appointments_primary(); build_secondary_indexes();

    cout << "\n--- 2. Add (5 doctors, 10 appointments) ---\n";
    CHECK("add D001", add_doctor("D001", "Ahmed Ali", "Cardiology", "Cairo"));
    CHECK("add D002", add_doctor("D002", "Sara Hassan", "Dermatology", "Giza"));
    CHECK("add D003", add_doctor("D003", "Omar Khaled", "Cardiology", "Alexandria"));
    CHECK("add D004", add_doctor("D004", "Mona Samir", "Pediatrics", "Cairo"));
    CHECK("add D005", add_doctor("D005", "Youssef Nabil", "Neurology", "Giza"));
    const char* docs[10] = {"D001","D001","D002","D002","D003","D003","D004","D004","D005","D001"};
    bool all = true;
    for (int i = 0; i < 10; ++i) {
        char id[8]; sprintf(id, "A%03d", i + 1);
        all = add_appointment(id, docs[i], "2026-11-01") && all;
    }
    CHECK("add 10 appointments", all);
    CHECK("doctors.dat = 4 + 5*95 = 479 bytes", fsize(DOCTORS_FILE) == 479);
    CHECK("appointments.dat = 4 + 10*60 = 604 bytes", fsize(APPOINTMENTS_FILE) == 604);

    cout << "\n--- 3. Add validations ---\n";
    CHECK("duplicate Doctor ID rejected", !quiet([]{ return add_doctor("D001", "X", "Y", "Z"); }));
    CHECK("duplicate Appointment ID rejected", !quiet([]{ return add_appointment("A001", "D001", "d"); }));
    CHECK("file size unchanged after duplicates", fsize(DOCTORS_FILE) == 479 && fsize(APPOINTMENTS_FILE) == 604);
    CHECK("appointment with unknown doctor rejected", !quiet([]{ return add_appointment("A999", "D777", "d"); }));
    CHECK("Specialty 21 chars rejected", !quiet([]{ return add_doctor("D090", "N", string(21, 's'), "a"); }));
    CHECK("Address 31 chars rejected", !quiet([]{ return add_doctor("D091", "N", "s", string(31, 'a')); }));
    CHECK("Name 31 chars rejected", !quiet([]{ return add_doctor("D093", string(31, 'n'), "s", "a"); }));
    CHECK("Address of exactly 30 chars accepted", quiet([]{ return add_doctor("D094", "Max", "Spec", string(30, 'a')); }));
    CHECK("... and it is stored without overflow", has(query("Select Doctor Address from Doctors where Doctor ID='D094';"), string(30, 'a')));
    quiet([]{ return delete_doctor("D094"); });   // back to 5 doctors (D094 now in AVAIL LIST)

    cout << "\n--- 4. Delete + AVAIL LIST ---\n";
    // after the cleanup above: header points to D094's slot (offset 479-95? no: it was appended at 479)
    int d094 = 4 + 5 * 95;
    CHECK("header = offset of deleted D094 (" + to_string(d094) + ")", read_header(DOCTORS_FILE) == d094);
    CHECK("'*' marker written in the file", first_byte_at(DOCTORS_FILE, d094) == '*');
    CHECK("add reuses the deleted slot (no growth)", quiet([]{ return add_doctor("D006", "Hany", "Neuro", "Cairo"); }) && fsize(DOCTORS_FILE) == 574);
    CHECK("header back to -1 after reuse", read_header(DOCTORS_FILE) == -1);
    CHECK("D006 stored in D094's old slot", primary_search_doctor("D006") == d094);
    CHECK("delete D006 (so we continue with 5 doctors)", quiet([]{ return delete_doctor("D006"); }));

    CHECK("delete appointment A009", quiet([]{ return delete_appointment("A009"); }));
    CHECK("delete doctor D005 (no appointments left)", quiet([]{ return delete_doctor("D005"); }));
    CHECK("delete missing doctor -> warning (false)", !quiet([]{ return delete_doctor("D005"); }));
    CHECK("delete missing appointment -> warning (false)", !quiet([]{ return delete_appointment("A009"); }));
    CHECK("delete doctor having appointments rejected", !quiet([]{ return delete_doctor("D002"); }));
    CHECK("print deleted doctor -> not found", !quiet([]{ return print_doctor("D005"); }));
    CHECK("deleted doctor not in primary index", primary_search_doctor("D005") == -1);

    cout << "\n--- 5. Several deleted records (AVAIL LIST chain, LIFO) ---\n";
    // A009 is already deleted (section 4). Now delete A001 then A003 -> chain: A003 -> A001 -> A009
    int a009 = 4 + 8 * 60, a003 = 4 + 2 * 60, a001 = 4;
    CHECK("delete A001", quiet([]{ return delete_appointment("A001"); }));
    CHECK("delete A003", quiet([]{ return delete_appointment("A003"); }));
    long sizeBefore = fsize(APPOINTMENTS_FILE);
    CHECK("header points to the last deleted (A003)", read_header(APPOINTMENTS_FILE) == a003);
    CHECK("1st new appointment takes A003's slot", quiet([]{ return add_appointment("A011", "D001", "x"); }) && primary_search_appointment("A011") == a003);
    CHECK("header now points to A001's slot", read_header(APPOINTMENTS_FILE) == a001);
    CHECK("2nd new appointment takes A001's slot", quiet([]{ return add_appointment("A012", "D001", "y"); }) && primary_search_appointment("A012") == a001);
    CHECK("3rd new appointment takes A009's slot", quiet([]{ return add_appointment("A013", "D001", "z"); }) && primary_search_appointment("A013") == a009);
    CHECK("file did not grow", fsize(APPOINTMENTS_FILE) == sizeBefore);
    CHECK("AVAIL LIST empty again (-1)", read_header(APPOINTMENTS_FILE) == -1);
    CHECK("4th new appointment appends at the end", quiet([]{ return add_appointment("A014", "D001", "w"); }) && fsize(APPOINTMENTS_FILE) == sizeBefore + 60);

    cout << "\n--- 6. Non-key update ---\n";
    CHECK("update doctor name D001 -> Zed", quiet([]{ return update_doctor_name("D001", "Zed"); }));
    CHECK("query by new name finds it", has(query("Select all from Doctors where Doctor Name='Zed';"), "1 row(s)"));
    CHECK("query by old name finds nothing", has(query("Select all from Doctors where Doctor Name='Ahmed Ali';"), "0 row(s)"));
    CHECK("name longer than 30 rejected", !quiet([]{ return update_doctor_name("D001", string(31, 'n')); }));
    CHECK("update name of missing doctor -> false", !quiet([]{ return update_doctor_name("D555", "x"); }));
    CHECK("update appointment date", quiet([]{ return update_appointment_date("A002", "2030-01-01"); }));
    AppointmentRecord ar{}; get_appointment("A002", ar);
    CHECK("new date really in the file", get_field(ar.date, APPT_DATE_SIZE) == "2030-01-01");
    CHECK("date longer than 30 rejected", !quiet([]{ return update_appointment_date("A002", string(31, 'd')); }));

    cout << "\n--- 7. Key update (shifting) ---\n";
    CHECK("D001 -> D999 (moves right)", quiet([]{ return update_doctor_id("D001", "D999"); }));
    CHECK("D004 -> D000 (moves left)", quiet([]{ return update_doctor_id("D004", "D000"); }));
    CHECK("D003 -> D0035 (small move)", quiet([]{ return update_doctor_id("D003", "D0035"); }));
    CHECK("primary index still sorted", sorted_asc(doctors_primary));
    CHECK("order is D000 D002 D0035 D999",
          doctors_primary.size() == 4 && doctors_primary[0].key == "D000" && doctors_primary[1].key == "D002" &&
          doctors_primary[2].key == "D0035" && doctors_primary[3].key == "D999");
    CHECK("old ID not found, new ID found", primary_search_doctor("D001") == -1 && primary_search_doctor("D999") != -1);
    CHECK("record in file has the new ID", [] { DoctorRecord r{}; return get_doctor("D999", r) && get_field(r.id, DOC_ID_SIZE) == "D999"; }());
    CHECK("appointments moved to new Doctor ID", secondary_search(appointments_doctor_index, "D001").empty() &&
          secondary_search(appointments_doctor_index, "D999").size() >= 3);
    CHECK("appointment record has new Doctor ID", [] { AppointmentRecord a{}; return get_appointment("A002", a) && get_field(a.doctor_id, APPT_DOCID_SIZE) == "D999"; }());
    CHECK("name index still points to renamed doctor", secondary_search(doctors_name_index, "Zed") == vector<string>(1, "D999"));
    CHECK("update to an existing ID rejected", !quiet([]{ return update_doctor_id("D002", "D999"); }));
    CHECK("update of a missing ID rejected", !quiet([]{ return update_doctor_id("D555", "D556"); }));

    cout << "\n--- 8. Queries ---\n";
    CHECK("primary index query", has(query("Select all from Doctors where Doctor ID='D002';"), "Primary Index") &&
                                  has(query("Select all from Doctors where Doctor ID='D002';"), "1 row(s)"));
    CHECK("appointments by Doctor ID (secondary)", has(query("Select all from Appointments where Doctor ID='D999';"), "Secondary Index (Doctor ID)"));
    CHECK("select one column only", !has(query("Select Doctor Name from Doctors where Doctor Name='Zed';"), "Doctor Specialty"));
    CHECK("name AND specialty (intersection)", [] { string o = query("Select all from Doctors where Doctor Name='Zed' and Doctor Specialty='Cardiology';");
          return has(o, "1 row(s)") && has(o, "Secondary Index (Doctor Name)") && has(o, "Secondary Index (Doctor Specialty)"); }());
    CHECK("name AND wrong specialty -> 0 rows", has(query("Select all from Doctors where Doctor Name='Zed' and Doctor Specialty='Neurology';"), "0 row(s)"));
    CHECK("keywords are case-insensitive", has(query("SELECT ALL FROM DOCTORS WHERE DOCTOR ID='D002';"), "1 row(s)"));
    CHECK("bad query -> false", !quiet([]{ return run_query("Select from;"); }));

    cout << "\n--- 9. Indexes sorted + rebuild from files (restart simulation) ---\n";
    CHECK("all indexes sorted ascending", sorted_asc(doctors_primary) && sorted_asc(appointments_primary) &&
          sorted_asc(doctors_name_index) && sorted_asc(doctors_specialty_index) && sorted_asc(appointments_doctor_index));
    size_t nd = doctors_primary.size(), na = appointments_primary.size();
    string before = query("Select all from Doctors;") + query("Select all from Appointments;");
    doctors_primary.clear(); appointments_primary.clear();
    build_doctors_primary(); build_appointments_primary(); build_secondary_indexes();
    string after = query("Select all from Doctors;") + query("Select all from Appointments;");
    CHECK("same number of records after rebuild", doctors_primary.size() == nd && appointments_primary.size() == na);
    CHECK("same data after rebuild (restart)", before == after);
    CHECK("deleted records not resurrected", primary_search_doctor("D005") == -1 && primary_search_appointment("A009") == -1);

    cout << "\n=================================\n";
    cout << "PASSED: " << passed << "   FAILED: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}