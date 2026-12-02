#ifndef APPOINTMENTS_H
#define APPOINTMENTS_H

#include <gtk/gtk.h>

GtkWidget *appointments_tab_new(void);
void appointments_refresh_table(void);
void appointments_refresh_choices(void);
int appointment_find(int id);

#endif