#include "models.h"


Hospital hs;

const char *INSUARANCE_NAMES[] = {"None", "Public", "Private"};
const char *STATUS_NAMES[] = {"Outpatient", "Admitted", "Discharged"};
const char *APPT_STATUS_NAMES[] = {"Scheduled", "Completed", "Cancelled"};
const char *SPECIALIZATION_NAMES[] = {"General", "Pediatrics", "Surgery", "Cardiology", "Dermatology"};
const char *WARD_NAMES[] = {"General", "ICU", "Maternity", "Pediatric"};
const char *DAY_NAMES[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};

// BEds in each ward and price oer day (RWF), in the same order as WARD_NAMES 

const int WARD_BEDS[] = {20, 5, 10, 10 };
const double WARD_RATES[] = { 20000, 80000, 35000, 25000};



