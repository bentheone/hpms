#include <stdio.h>
#include <glib.h>
#include "models.h"
#include "storage.h"

#define DATA_FOLDER "data"
// Saves one list:  first hoow many times there are, then the items themselves
static void save_list(const char *fileName, const void *items, int itemSize, int count) {
    char path[100];
    FILE *file;

    sprintf(path, "%s/%s", DATA_FOLDER, fileName);
    file = fopen(path, "wb");

    if(file == NULL) {
        perror(path);
        return;
    }

    fwrite(&count, sizeof(int), 1, file);
    fwrite(items, itemSize, count, file);
    fclose(file);

}


// loads one list. if the file does nto exist yet the list simply stays empty

static int load_list(const char *fileName, void *items, int itemSize, int maxCount)
{
    char path[100];
    FILE *file;
    int count = 0;

    sprintf(path, "%s/%s", DATA_FOLDER, fileName);
    file = fopen(path, "rb"); // read, binary
    if(file == NULL)
        return 0; // if no file yet, just return without crush

    if(fread(&count, sizeof(int), 1, file) != 1 || count < 0 || count > maxCount)
        count = 0;  // damaged file: start empty
    else if (fread(items, itemSize, count, file) != (size_t)count)
        count = 0;

    fclose(file);
    return count;

}


// called once at startup


void storage_load_all(void)
{
    hs.patientCount = load_list("patients.dat", hs.patients, sizeof(Patient), MAX_PATIENTS);
    hs.doctorCount = load_list("doctors.dat", hs.doctors, sizeof(Doctor), MAX_DOCTORS);
    hs.appointmentCount = load_list("appointments.dat", hs.appointments, sizeof(Appointment), MAX_APPOINTMENTS);
    hs.recordCount = load_list("records.dat", hs.records, sizeof(MedicalRecord), MAX_RECORDS);
    hs.admissionCount = load_list("admissions.dat", hs.admission, sizeof(Admission), MAX_ADMISSIONS);
    hs.billCount = load_list("bills.dat", hs.bills, sizeof(Bill), MAX_BILLS);
    hs.historyCount = load_list("history.dat", hs.history, sizeof(HistoryEntry), MAX_HISTORY);
}

//called once when the program closes

void storage_save_all(void)
{
    g_mkdir_with_parents(DATA_FOLDER, 0755); // create the "data" folder if needed

    save_list("patients.dat", hs.patients, sizeof(Patient), hs.patientCount);
    save_list("doctors.dat", hs.doctors, sizeof(Doctor), hs.doctorCount);
    save_list("appointments.dat", hs.appointments, sizeof(Appointment),   hs.appointmentCount);
    save_list("records.dat",      hs.records,      sizeof(MedicalRecord), hs.recordCount);
    save_list("admissions.dat",   hs.admission,    sizeof(Admission),     hs.admissionCount);
    save_list("bills.dat",        hs.bills,        sizeof(Bill),          hs.billCount);
    save_list("history.dat",      hs.history,      sizeof(HistoryEntry),  hs.historyCount);
}