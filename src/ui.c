#include <glib.h>
#include "ui.h"

// shows a pop-up message with an OK button and waits until the user closes it type is GTK_MESSAGE_INFO for comfirmations or GTK_MESSAAGE_ERROR for errors

void ui_message(GtkWidget *anyWidget, GtkMessageType type, const char *text)
{
    GtkWidget *window = gtk_widget_get_toplevel(anyWidget);
    GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, type, GTK_BUTTONS_OK, "%s", text);
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);


}

// Asks a yes/no queestion returns 1 if th user clicks Yes, and 0 otherwise
int ui_confirm(GtkWidget *anyWidget, const char *question)
{
    GtkWidget *window = gtk_widget_get_toplevel(anyWidget);
    GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO, "%s", question);

    int answer = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    return answer == GTK_RESPONSE_YES;
}

// Creates a dropdown filled with the given texts with the first one selected

GtkWidget *ui_combo_new(const char *items[], int count)
{
    GtkWidget *combo = gtk_combo_box_text_new();
    int i;
    for ( i = 0; i < count; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), items[i]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 0);
    return combo;

    
}


// Puts a label and its field side by side in a grid at (row, col)

void ui_add_field(GtkWidget *grid, const char *labelText, GtkWidget *field, int row, int col)
{
    GtkWidget *label = gtk_label_new(labelText);
    gtk_widget_set_halign(label, GTK_ALIGN_END);
    gtk_grid_attach(GTK_GRID(grid), label, col, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), field, col + 1, row, 1, 1);
}


void ui_get_text(GtkWidget *entry, char *out, int size)
{
    g_strlcpy(out, gtk_entry_get_text(GTK_ENTRY(entry)), size);
    g_strstrip(out);
}