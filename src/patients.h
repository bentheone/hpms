#ifndef PATIENTS_H
#define PATIENTS_H

#include <gtk/gtk.h>

GtkWidget *patients_tab_new(void); // builds hte whole patients tab
void patients_refresh_table(void);
int patient_find(int id);
int patient_has_unpaid_bill(int id);

#endif
