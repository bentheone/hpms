#ifndef MODELS_H
#define MODELS_H

// Maximum number of records for each kind

#define MAX_PATIENTS 200
#define MAX_DOCTORS 50
#define MAX_APPOINTMENTS 500
#define MAX_RECORDS 500
#define MAX_ADMISSIONS 300
#define MAX_BILLS 300
#define MAX_HISTORY 1000
#define MAX_MEDICINES 3 /* per medical visit */

// Codes used instead of text
// Insurance
#define INSUARANCE_NONE 0
#define INSUARANCE_PUBLIC 1
#define INSUARANCE_PRIVATE 2

// Patient Status
#define STATUS_OUTPATIENT 0
#define STATUS_ADMITTED 1
#define STATUS_DISCHARGED 2


// Appointment status
#define APPT_SCHEDULED 0
#define APPT_COMPLETED 1
#define APPT_CANCELLED 2

// Wards
#define WARD_GENERAL 0
#define WARD_ICU 1
#define WARD_MATERNITY 2
#define WARD_PEDIATRIC 3
#define WARD_COUNT 4

// A date stored as three numbers

typedef struct {
    int day;
    int month;
    int year;

} Date;

typedef struct {
    char district[30];
    char sector[30];
} Address;


typedef struct {
    int id;
    char name[60];
    Date dob;
    int gender; /* 0 = Male, 1= Female*/
    char phone[20];
    Address address;
    char bloodGroup[4];
    char allergies[100];
    char emergencyContact[60];
    int insuarance;
    int status;
} Patient;


typedef struct {
    int id;
    char name[60];
    int specialisation;
    double fee;    /* consultation fee in RWF */
    int availableDays[7];  /* [0] = Monday ... [6] = Sunday, 1 = available */
} Doctor;


typedef struct {
    int id;
    int patientId;
    int doctorId;
    Date date;
    int hour;
    int status;
    int billed;
} Appointment;

typedef struct {
    char name[40];
    char dosage[30];
    int days;
    double price;
} Medicine;

typedef struct {
    int id;
    int appointmentId;
    int patientId;
    Date visitDate;
    char symptoms[150];
    char diagnosis[100];
    Medicine medicines[MAX_MEDICINES];
    int medicineCount;
    Date followUp;
    int billed;  /* 1 once its medicines are on a bill */
} MedicalRecord;

typedef struct {
    int id;
    int patientId;     /* the admitted patient */
    int ward;
    int bed;
    Date admitDate;
    Date dischargeDate;
    int active;
    int daysStayed;
    int billed;
}Admission;

typedef struct {
    int id;
    int patientId;
    Date date;
    double consultationFees;
    double bedCharges;
    double medicineCharges;
    double labCharges;
    double total;
    double insuranceCovered;
    double payable;          /* what the patient pays, after insurance and discount */
    double discountPercent;  /* 0 if no discount */
    char discountReason[30];
    int paid;                /* 1 = Paid, 0 = Unpaid */
} Bill;

typedef struct {
    char timestamp[24];
    Date date;
    char action[20];
    int patientId;
    int doctorId;
    char details[120];
} HistoryEntry;

typedef struct {
    Patient patients[MAX_PATIENTS];
    int patientCount;
    Doctor doctors[MAX_DOCTORS];
    int doctorCount;
    Appointment appointments[MAX_APPOINTMENTS];
    int appointmentCount;
    MedicalRecord records[MAX_RECORDS];
    int recordCount;
    Admission admission[MAX_ADMISSIONS];
    int admissionCount;
    Bill bills[MAX_BILLS];
    int billCount;
    HistoryEntry history[MAX_HISTORY];
    int historyCount;
} Hospital;

extern Hospital hs;

extern const char *INSUARANCE_NAMES[];
extern const char *STATUS_NAMES[];
extern const char *APPT_STATUS_NAMES[];
extern const char *SPECIALIZATION_NAMES[];
extern const char *WARD_NAMES[];
extern const char *DAY_NAMES[];
extern const int WARD_BEDS[];
extern const double WARD_RATES[];

#endif
