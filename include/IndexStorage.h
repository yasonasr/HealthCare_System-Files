#ifndef INDEX_STORAGE_H
#define INDEX_STORAGE_H
// Persists the 5 in-memory indexes (vectors) in indexes/*.idx
// File layout: [int count] then count * ( char key[IDX_KEY_SIZE] + int value )
//   value = record offset (Primary Index) or head of the chain (Secondary Index)
// Every function that changes an index calls save_*, so the files always mirror the vectors.
#include <string>
#include "PrimaryIndex.h"
#include "SecondaryIndex.h"
using namespace std;

const int IDX_KEY_SIZE = 30;                       // >= the longest indexed field (Doctor Name = 30)

const string DOCTORS_PRIMARY_IDX      = "indexes/doctors_primary.idx";
const string APPOINTMENTS_PRIMARY_IDX = "indexes/appointments_primary.idx";
const string DOCTORS_NAME_IDX         = "indexes/doctors_name.idx";
const string DOCTORS_SPECIALTY_IDX    = "indexes/doctors_specialty.idx";
const string APPOINTMENTS_DOCTOR_IDX  = "indexes/appointments_doctor.idx";

extern bool index_autosave;                        // false only while an index is being rebuilt in bulk

bool save_primary(const PrimaryIndex& index);      // rewrites the file that belongs to this index
bool save_secondary(const SecondaryIndex& index);
bool save_all_indexes();
bool load_all_indexes();                           // false -> caller must rebuild from the data files
#endif
