#include "../include/IndexStorage.h"
#include "../include/LinkedList.h"
#include "../include/RecordStructures.h"
#include <cstdio>
#include <fstream>
#include <utility>
using namespace std;

bool index_autosave = true;

typedef vector< pair<string, int> > Rows;

static string file_of(const PrimaryIndex& i) {
    if (&i == &doctors_primary)      return DOCTORS_PRIMARY_IDX;
    if (&i == &appointments_primary) return APPOINTMENTS_PRIMARY_IDX;
    return "";                                      // a temporary vector: nothing to persist
}
static string file_of(const SecondaryIndex& i) {
    if (&i == &doctors_name_index)        return DOCTORS_NAME_IDX;
    if (&i == &doctors_specialty_index)   return DOCTORS_SPECIALTY_IDX;
    if (&i == &appointments_doctor_index) return APPOINTMENTS_DOCTOR_IDX;
    return "";
}

// writes to a temp file then swaps it in, so a crash never leaves a half-written index
static bool write_rows(const string& path, const Rows& rows) {
    string tmp = path + ".tmp";
    {
        ofstream out(tmp.c_str(), ios::binary | ios::trunc);
        if (!out) return false;
        int count = (int)rows.size();
        out.write(reinterpret_cast<const char*>(&count), sizeof(int));
        char key[IDX_KEY_SIZE];
        for (size_t i = 0; i < rows.size(); ++i) {
            set_field(key, IDX_KEY_SIZE, rows[i].first);
            out.write(key, IDX_KEY_SIZE);
            out.write(reinterpret_cast<const char*>(&rows[i].second), sizeof(int));
        }
        if (!out) return false;
    }
    remove(path.c_str());                           // needed on Windows (rename fails if target exists)
    return rename(tmp.c_str(), path.c_str()) == 0;
}

static bool read_rows(const string& path, Rows& rows) {
    ifstream in(path.c_str(), ios::binary | ios::ate);
    if (!in) return false;
    long size = (long)in.tellg();
    in.seekg(0);
    int count = -1;
    in.read(reinterpret_cast<char*>(&count), sizeof(int));
    long entry = IDX_KEY_SIZE + (long)sizeof(int);
    if (!in || count < 0 || size != (long)sizeof(int) + count * entry) return false;   // corrupt / stale
    rows.clear();
    char key[IDX_KEY_SIZE];
    for (int i = 0; i < count; ++i) {
        int value;
        in.read(key, IDX_KEY_SIZE);
        in.read(reinterpret_cast<char*>(&value), sizeof(int));
        if (!in) return false;
        rows.push_back(make_pair(get_field(key, IDX_KEY_SIZE), value));
    }
    return true;
}

bool save_primary(const PrimaryIndex& index) {
    string path = file_of(index);
    if (path.empty()) return true;
    Rows rows;
    for (size_t i = 0; i < index.size(); ++i) rows.push_back(make_pair(index[i].key, index[i].offset));
    return write_rows(path, rows);
}

bool save_secondary(const SecondaryIndex& index) {
    string path = file_of(index);
    if (path.empty()) return true;
    Rows rows;
    for (size_t i = 0; i < index.size(); ++i) rows.push_back(make_pair(index[i].key, index[i].head));
    return write_rows(path, rows);
}

bool save_all_indexes() {
    bool ok = save_primary(doctors_primary);
    ok = save_primary(appointments_primary) && ok;
    ok = save_secondary(doctors_name_index) && ok;
    ok = save_secondary(doctors_specialty_index) && ok;
    ok = save_secondary(appointments_doctor_index) && ok;
    return ok;
}

bool load_all_indexes() {
    Rows dp, ap, dn, ds, ad;
    ifstream links(LINKS_FILE.c_str(), ios::binary);          // chains must exist too
    if (!links) return false;
    if (!read_rows(DOCTORS_PRIMARY_IDX, dp) || !read_rows(APPOINTMENTS_PRIMARY_IDX, ap) ||
        !read_rows(DOCTORS_NAME_IDX, dn) || !read_rows(DOCTORS_SPECIALTY_IDX, ds) ||
        !read_rows(APPOINTMENTS_DOCTOR_IDX, ad)) return false;

    doctors_primary.clear(); appointments_primary.clear();
    doctors_name_index.clear(); doctors_specialty_index.clear(); appointments_doctor_index.clear();
    for (size_t i = 0; i < dp.size(); ++i) { PrimaryEntry e = { dp[i].first, dp[i].second }; doctors_primary.push_back(e); }
    for (size_t i = 0; i < ap.size(); ++i) { PrimaryEntry e = { ap[i].first, ap[i].second }; appointments_primary.push_back(e); }
    for (size_t i = 0; i < dn.size(); ++i) { SecondaryEntry e = { dn[i].first, dn[i].second }; doctors_name_index.push_back(e); }
    for (size_t i = 0; i < ds.size(); ++i) { SecondaryEntry e = { ds[i].first, ds[i].second }; doctors_specialty_index.push_back(e); }
    for (size_t i = 0; i < ad.size(); ++i) { SecondaryEntry e = { ad[i].first, ad[i].second }; appointments_doctor_index.push_back(e); }
    return true;
}
