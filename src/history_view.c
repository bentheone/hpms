/*
 * history_view.c - Phase 8: the History tab. Shows every operation saved by
 * history_add(), newest first, with filters by action, patient and date range.
 * (Called history_view.c because history.c already exists: history.c WRITES
 *  the log, this file SHOWS it.)
 *
 * Review tags: [NEW CONCEPT]  [RULE]  [RENDER]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "models.h"
#include "dates.h"
#include "ui.h"
#include "patients.h"
#include "doctors.h"
#include "history_view.h"

enum { COL_TIME, COL_ACTION, COL_PATIENT, COL_DOCTOR, COL_DETAILS, NUM_COLS };

/* Every action name that history_add() is called with in the program */
static const char *ACTIONS[] = {
    "All actions", "Register", "Remove", "Add Doctor", "Remove Doctor", "Book",
    "Complete", "Cancel", "Visit", "Admit", "Discharge", "Bill", "Payment", "Discount"
};
#define ACTION_COUNT 14

static GtkWidget *actionCombo, *patientCombo, *fromEntry, *toEntry, *countLabel;
static GtkListStore *store;

static int combo_get_id(GtkWidget *combo)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
    if (id == NULL)
        return 0;
    return atoi(id);
}

void history_refresh_choices(void)
{
    char idText[20], label[100], old[20] = "";
    int i;

    if (gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)) != NULL)
        g_strlcpy(old, gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)), sizeof(old));

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(patientCombo));
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(patientCombo), "0", "All patients");
    for (i = 0; i < hs.patientCount; i++) {
        sprintf(idText, "%d", hs.patients[i].id);
        sprintf(label, "%d - %s", hs.patients[i].id, hs.patients[i].name);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(patientCombo), idText, label);
    }
    if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(patientCombo), old))
        gtk_combo_box_set_active(GTK_COMBO_BOX(patientCombo), 0);
}

/* [NEW CONCEPT] Several optional filters combined:
   an entry is shown only if it passes EVERY filter that is switched on.
   A filter that is "off" (All / empty date) lets everything through. */
void history_refresh_table(void)
{
    GtkTreeIter row;
    char patient[80], doctor[80], text[30], counter[80];
    int actionIndex = gtk_combo_box_get_active(GTK_COMBO_BOX(actionCombo));   /* 0 = all */
    int patientId = combo_get_id(patientCombo);                              /* 0 = all */
    Date from, to;
    int useFrom, useTo, i, pos, shown = 0;

    /* An empty or invalid date box simply means "no limit" */
    ui_get_text(fromEntry, text, sizeof(text));
    useFrom = date_parse(text, &from);
    ui_get_text(toEntry, text, sizeof(text));
    useTo = date_parse(text, &to);

    gtk_list_store_clear(store);
    for (i = hs.historyCount - 1; i >= 0; i--) {               /* newest first */
        HistoryEntry *h = &hs.history[i];

        if (actionIndex > 0 && strcmp(h->action, ACTIONS[actionIndex]) != 0)
            continue;
        if (patientId != 0 && h->patientId != patientId)
            continue;
        if (useFrom && date_compare(h->date, from) < 0)
            continue;
        if (useTo && date_compare(h->date, to) > 0)
            continue;

        if (h->patientId == 0)
            strcpy(patient, "-");
        else {
            pos = patient_find(h->patientId);
            sprintf(patient, "%d - %s", h->patientId, pos == -1 ? "(removed)" : hs.patients[pos].name);
        }
        if (h->doctorId == 0)
            strcpy(doctor, "-");
        else {
            pos = doctor_find(h->doctorId);
            sprintf(doctor, "%d - %s", h->doctorId, pos == -1 ? "(removed)" : hs.doctors[pos].name);
        }

        gtk_list_store_append(store, &row);
        gtk_list_store_set(store, &row,
                           COL_TIME, h->timestamp,
                           COL_ACTION, h->action,
                           COL_PATIENT, patient,
                           COL_DOCTOR, doctor,
                           COL_DETAILS, h->details,
                           -1);
        shown++;
    }

    /* [RENDER] A small counter under the filters */
    sprintf(counter, "Showing %d of %d entries", shown, hs.historyCount);
    gtk_label_set_text(GTK_LABEL(countLabel), counter);
}

static void on_clear_filters(GtkButton *button, gpointer data)
{
    gtk_combo_box_set_active(GTK_COMBO_BOX(actionCombo), 0);
    gtk_combo_box_set_active(GTK_COMBO_BOX(patientCombo), 0);
    gtk_entry_set_text(GTK_ENTRY(fromEntry), "");
    gtk_entry_set_text(GTK_ENTRY(toEntry), "");
    history_refresh_table();
}

static void add_column(GtkWidget *tree, const char *title, int colIndex)
{
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(
        title, renderer, "text", colIndex, NULL);
    gtk_tree_view_column_set_resizable(column, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tree), column);
}

GtkWidget *history_tab_new(void)
{
    GtkWidget *page, *grid, *applyButton, *clearButton, *tree, *scroll;

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);

    actionCombo = ui_combo_new(ACTIONS, ACTION_COUNT);
    patientCombo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(patientCombo, 240, -1);
    fromEntry = gtk_entry_new();
    toEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(fromEntry), "dd-mm-yyyy (any)");
    gtk_entry_set_placeholder_text(GTK_ENTRY(toEntry), "dd-mm-yyyy (any)");
    applyButton = gtk_button_new_with_label("Apply Filter");
    clearButton = gtk_button_new_with_label("Clear");

    ui_add_field(grid, "Action:", actionCombo, 0, 0);
    ui_add_field(grid, "Patient:", patientCombo, 0, 2);
    ui_add_field(grid, "From date:", fromEntry, 1, 0);
    ui_add_field(grid, "To date:", toEntry, 1, 2);
    gtk_grid_attach(GTK_GRID(grid), applyButton, 4, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), clearButton, 5, 1, 1, 1);
    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 0);

    countLabel = gtk_label_new("");
    gtk_widget_set_halign(countLabel, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(page), countLabel, FALSE, FALSE, 0);

    g_signal_connect_swapped(applyButton, "clicked", G_CALLBACK(history_refresh_table), NULL);
    g_signal_connect(clearButton, "clicked", G_CALLBACK(on_clear_filters), NULL);

    store = gtk_list_store_new(NUM_COLS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                               G_TYPE_STRING, G_TYPE_STRING);
    tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    add_column(tree, "Date & time", COL_TIME);
    add_column(tree, "Action", COL_ACTION);
    add_column(tree, "Patient", COL_PATIENT);
    add_column(tree, "Doctor", COL_DOCTOR);
    add_column(tree, "Details", COL_DETAILS);

    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    history_refresh_choices();
    history_refresh_table();
    return page;
}
