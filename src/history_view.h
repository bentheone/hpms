#ifndef HISTORY_VIEW_H
#define HISTORY_VIEW_H

#include <gtk/gtk.h>

GtkWidget *history_tab_new(void);
void history_refresh_choices(void);
void history_refresh_table(void);

#endif
