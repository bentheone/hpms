#ifndef ADMISSIONS_H
#define ADMISSIONS_H

#include <gtk/gtk.h>

GtkWidget *admissions_tab_new(void);
void admissions_refresh_choices(void);
void admissions_refresh_table(void);
double admission_cost(int admissionPos);

#endif
