#ifndef UI_H
#define UI_H

#include <gtk/gtk.h>

void ui_message(GtkWidget *anyWidget, GtkMessageType type, const char *text);
int ui_confirm(GtkWidget *anyWidget, const char *question);
GtkWidget *ui_combo_new(const char *items[], int count);
void ui_add_field(GtkWidget *grid, const char *labelText, GtkWidget *field, int row, int col);
void ui_get_text(GtkWidget *entry, char *out, int size);




#endif