#ifndef BILLING_H
#define BILLING_H

#include <gtk/gtk.h>

GtkWidget *billing_tab_new(void);
void billing_refresh_choices(void);
void billing_refresh_table(void);

#endif
