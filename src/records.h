#ifndef RECORDS_H
#define RECORDS_H

#include <gtk/gtk.h>

GtkWidget *records_tab_new(void);
void records_refresh_choices(void);
void records_refresh_table(void);
double record_medicine_total(int recordId);

#endif