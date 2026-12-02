#ifndef DOCTORS_H
#define DOCTORS_H

#include <gtk/gtk.h>

GtkWidget *doctors_tab_new(void);
void doctors_refresh_table(void);
int doctor_find(int id);



#endif