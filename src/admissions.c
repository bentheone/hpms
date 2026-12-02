/*
 * admissions.c - Phase 6: admit a patient to a ward bed, discharge them,
 * count the days stayed. Admitted patients turn RED in the Patients table.
 *
 * Review tags used in this file (search for them):
 *   [NEW CONCEPT]  something in C or GTK you have not seen in earlier phases
 *   [RULE]         a business rule (what the hospital allows or refuses)
 *   [RENDER]       a new way of showing something on screen
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "models.h"
#include "dates.h"
#include "history.h"
#include "ui.h"
#include "patients.h"
#include "admissions.h"

/* Columns of the admissions table (same order as gtk_list_store_new below!) */
enum {
    COL_ID, COL_PATIENT, COL_WARD, COL_BED, COL_ADMITTED, COL_DISCHARGED,
    COL_DAYS, COL_COST, COL_STATUS, COL_COLOR, NUM_COLS
};

static GtkWidget *patientCombo, *wardCombo, *bedCombo, *admitDateEntry;
static GtkWidget *dischargeDateEntry, *occupancyLabel;
static GtkListStore *store;
static int selectedId = 0;

/* ---------- Small helpers ---------- */

static int combo_get_id(GtkWidget *combo)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
    if (id == NULL)
        return 0;
    return atoi(id);
}

static int admission_find(int id)
{
    int i;
    for (i = 0; i < hs.admissionCount; i++)
        if (hs.admission[i].id == id)
            return i;
    return -1;
}

static int next_admission_id(void)
{
    int i, maxId = 0;
    for (i = 0; i < hs.admissionCount; i++)
        if (hs.admission[i].id > maxId)
            maxId = hs.admission[i].id;
    return maxId + 1;
}

/* [RULE] A bed is taken while an ACTIVE admission uses it.
   After discharge (active = 0) the same bed can be given to someone else. */
static int bed_is_taken(int ward, int bed)
{
    int i;
    for (i = 0; i < hs.admissionCount; i++)
        if (hs.admission[i].active && hs.admission[i].ward == ward && hs.admission[i].bed == bed)
            return 1;
    return 0;
}

static int beds_used(int ward)
{
    int i, used = 0;
    for (i = 0; i < hs.admissionCount; i++)
        if (hs.admission[i].active && hs.admission[i].ward == ward)
            used++;
    return used;
}

/* Days to charge for a stay.
   [RULE] Every started day counts, and the minimum charge is 1 day
   (admitted and discharged on the same day = 1 day). */
static int days_to_charge(Date from, Date to)
{
    int days = date_days_between(from, to);
    return days < 1 ? 1 : days;
}

/* Cost of one stay: days x price per day of the ward.
   For a patient still admitted we count up to today (an estimate). */
double admission_cost(int pos)
{
    Admission *a = &hs.admission[pos];
    int days = a->active ? days_to_charge(a->admitDate, date_today()) : a->daysStayed;
    return days * WARD_RATES[a->ward];
}

/* ---------- Dropdowns ---------- */

/* [NEW CONCEPT] A dropdown whose items depend on ANOTHER dropdown:
   the bed list is rebuilt every time a different ward is chosen,
   and only the FREE beds of that ward are offered. */
static void refill_beds(void)
{
    int ward = gtk_combo_box_get_active(GTK_COMBO_BOX(wardCombo));
    char idText[12], label[20];
    int b;

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(bedCombo));
    if (ward < 0)
        return;
    for (b = 1; b <= WARD_BEDS[ward]; b++) {
        if (bed_is_taken(ward, b))
            continue;
        sprintf(idText, "%d", b);
        sprintf(label, "Bed %d", b);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(bedCombo), idText, label);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(bedCombo), 0);
}

static void on_ward_changed(GtkComboBox *combo, gpointer data)
{
    refill_beds();
}

/* [RENDER] One line that shows how full each ward is, e.g.
   "Beds in use:  General 3/20   ICU 1/5   Maternity 0/10   Pediatric 2/10" */
static void refresh_occupancy(void)
{
    char text[200], part[50];
    int w;

    strcpy(text, "Beds in use: ");
    for (w = 0; w < WARD_COUNT; w++) {
        sprintf(part, "   %s %d/%d", WARD_NAMES[w], beds_used(w), WARD_BEDS[w]);
        g_strlcat(text, part, sizeof(text));
    }
    gtk_label_set_text(GTK_LABEL(occupancyLabel), text);
}

/* Patient dropdown: everyone who is NOT admitted right now.
   [RULE] A discharged patient may be admitted again later. */
void admissions_refresh_choices(void)
{
    char idText[20], label[100], old[20] = "";
    int i;

    if (gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)) != NULL)
        g_strlcpy(old, gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)), sizeof(old));

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(patientCombo));
    for (i = 0; i < hs.patientCount; i++) {
        Patient *p = &hs.patients[i];
        if (p->status == STATUS_ADMITTED)
            continue;
        sprintf(idText, "%d", p->id);
        sprintf(label, "%d - %s", p->id, p->name);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(patientCombo), idText, label);
    }
    if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(patientCombo), old))
        gtk_combo_box_set_active(GTK_COMBO_BOX(patientCombo), 0);

    refill_beds();
    refresh_occupancy();
}

/* ---------- The table ---------- */

void admissions_refresh_table(void)
{
    GtkTreeIter row;
    char patient[80], admitted[11], discharged[11], days[10], cost[30];
    int i, pos;

    gtk_list_store_clear(store);
    for (i = hs.admissionCount - 1; i >= 0; i--) {          /* newest first */
        Admission *a = &hs.admission[i];

        pos = patient_find(a->patientId);
        sprintf(patient, "%d - %s", a->patientId, pos == -1 ? "(removed)" : hs.patients[pos].name);
        date_to_string(a->admitDate, admitted);

        if (a->active) {
            strcpy(discharged, "-");
            sprintf(days, "%d so far", days_to_charge(a->admitDate, date_today()));
        } else {
            date_to_string(a->dischargeDate, discharged);
            sprintf(days, "%d", a->daysStayed);
        }
        sprintf(cost, "%.0f RWF", admission_cost(i));

        gtk_list_store_append(store, &row);
        gtk_list_store_set(store, &row,
                           COL_ID, a->id,
                           COL_PATIENT, patient,
                           COL_WARD, WARD_NAMES[a->ward],
                           COL_BED, a->bed,
                           COL_ADMITTED, admitted,
                           COL_DISCHARGED, discharged,
                           COL_DAYS, days,
                           COL_COST, cost,
                           COL_STATUS, a->active ? "Admitted" : "Discharged",
                           /* [RENDER] active stays are red, like admitted patients */
                           COL_COLOR, a->active ? "red" : NULL,
                           -1);
    }
}

static void add_column(GtkWidget *tree, const char *title, int colIndex)
{
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(
        title, renderer, "text", colIndex, "foreground", COL_COLOR, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tree), column);
}

/* Everything that must be redrawn after an admit or a discharge */
static void refresh_all(void)
{
    admissions_refresh_choices();
    admissions_refresh_table();
    patients_refresh_table();        /* the patient's row changes colour (red / white) */
}

/* ---------- Button actions ---------- */

static void on_admit(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Admission a;
    char text[30], message[200];
    int patientPos;

    if (hs.admissionCount == MAX_ADMISSIONS) {
        ui_message(w, GTK_MESSAGE_ERROR, "The admissions list is full.");
        return;
    }
    memset(&a, 0, sizeof(a));

    /* 1. Patient */
    a.patientId = combo_get_id(patientCombo);
    patientPos = patient_find(a.patientId);
    if (patientPos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Choose a patient from the list.");
        return;
    }
    /* [RULE] A patient can only have one active admission at a time.
       (The dropdown already hides admitted patients; this is a second safety check.) */
    if (hs.patients[patientPos].status == STATUS_ADMITTED) {
        ui_message(w, GTK_MESSAGE_ERROR, "This patient is already admitted.");
        return;
    }

    /* 2. Ward and bed */
    a.ward = gtk_combo_box_get_active(GTK_COMBO_BOX(wardCombo));
    a.bed = combo_get_id(bedCombo);
    /* [RULE] A full ward cannot take more patients */
    if (a.bed == 0) {
        sprintf(message, "The %s ward is full. Choose another ward.", WARD_NAMES[a.ward]);
        ui_message(w, GTK_MESSAGE_ERROR, message);
        return;
    }
    if (bed_is_taken(a.ward, a.bed)) {
        ui_message(w, GTK_MESSAGE_ERROR, "That bed is already taken.");
        return;
    }

    /* 3. Admission date: real and not in the future */
    ui_get_text(admitDateEntry, text, sizeof(text));
    if (!date_parse(text, &a.admitDate)) {
        ui_message(w, GTK_MESSAGE_ERROR, "Admission date must be a real date written as dd-mm-yyyy.");
        return;
    }
    /* [RULE] You cannot admit someone in the future */
    if (date_compare(a.admitDate, date_today()) > 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "Admission date cannot be in the future.");
        return;
    }

    /* 4. Save, and change the PATIENT's status too */
    a.id = next_admission_id();
    a.active = 1;
    hs.admission[hs.admissionCount] = a;
    hs.admissionCount++;
    hs.patients[patientPos].status = STATUS_ADMITTED;     /* -> red row in Patients */

    sprintf(message, "Admitted to %s ward, bed %d (admission %d)", WARD_NAMES[a.ward], a.bed, a.id);
    history_add("Admit", a.patientId, 0, message);

    refresh_all();
    sprintf(message, "%s admitted to %s ward, bed %d.", hs.patients[patientPos].name, WARD_NAMES[a.ward], a.bed);
    ui_message(w, GTK_MESSAGE_INFO, message);
}

static void on_discharge(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Admission *a;
    Date discharge;
    char text[30], message[200];
    int pos, patientPos;

    pos = admission_find(selectedId);
    if (pos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Click an admission in the table first.");
        return;
    }
    /* [NEW CONCEPT] A pointer into the array: changing a->... changes the saved admission
       directly, no need to copy it back afterwards. */
    a = &hs.admission[pos];
    if (!a->active) {
        ui_message(w, GTK_MESSAGE_ERROR, "This patient has already been discharged.");
        return;
    }

    ui_get_text(dischargeDateEntry, text, sizeof(text));
    if (!date_parse(text, &discharge)) {
        ui_message(w, GTK_MESSAGE_ERROR, "Discharge date must be a real date written as dd-mm-yyyy.");
        return;
    }
    /* [RULE] Discharge cannot happen before admission, nor in the future */
    if (date_compare(discharge, a->admitDate) < 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "Discharge date cannot be before the admission date.");
        return;
    }
    if (date_compare(discharge, date_today()) > 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "Discharge date cannot be in the future.");
        return;
    }

    sprintf(message, "Discharge admission %d? This frees the bed.", a->id);
    if (!ui_confirm(w, message))
        return;

    a->dischargeDate = discharge;
    a->daysStayed = days_to_charge(a->admitDate, discharge);
    a->active = 0;
    a->billed = 0;                          /* the stay is now ready to be billed */

    patientPos = patient_find(a->patientId);
    if (patientPos != -1)
        hs.patients[patientPos].status = STATUS_DISCHARGED;

    sprintf(message, "Discharged after %d day(s) in %s, cost %.0f RWF",
            a->daysStayed, WARD_NAMES[a->ward], admission_cost(pos));
    history_add("Discharge", a->patientId, 0, message);

    refresh_all();
    ui_message(w, GTK_MESSAGE_INFO, message);
}

static void on_row_selected(GtkTreeSelection *selection, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter row;

    if (gtk_tree_selection_get_selected(selection, &model, &row))
        gtk_tree_model_get(model, &row, COL_ID, &selectedId, -1);
    else
        selectedId = 0;
}

/* ---------- Building the tab ---------- */

GtkWidget *admissions_tab_new(void)
{
    GtkWidget *page, *grid, *buttons, *admitButton, *dischargeButton, *tree, *scroll;
    char today[11];

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);

    patientCombo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(patientCombo, 260, -1);
    wardCombo = ui_combo_new(WARD_NAMES, WARD_COUNT);
    bedCombo  = gtk_combo_box_text_new();
    admitDateEntry = gtk_entry_new();

    /* [RENDER] Date fields start filled with today's date: the common case needs no typing */
    date_to_string(date_today(), today);
    gtk_entry_set_text(GTK_ENTRY(admitDateEntry), today);

    ui_add_field(grid, "Patient:", patientCombo, 0, 0);
    ui_add_field(grid, "Admission date:", admitDateEntry, 0, 2);
    ui_add_field(grid, "Ward:", wardCombo, 1, 0);
    ui_add_field(grid, "Bed:", bedCombo, 1, 2);
    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 0);

    g_signal_connect(wardCombo, "changed", G_CALLBACK(on_ward_changed), NULL);

    /* Buttons row: Admit on the left, discharge date + Discharge on the right */
    buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    admitButton = gtk_button_new_with_label("Admit Patient");
    dischargeButton = gtk_button_new_with_label("Discharge Selected");
    dischargeDateEntry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(dischargeDateEntry), today);
    gtk_box_pack_start(GTK_BOX(buttons), admitButton, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), dischargeButton, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), dischargeDateEntry, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), gtk_label_new("Discharge date:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), buttons, FALSE, FALSE, 0);

    g_signal_connect(admitButton, "clicked", G_CALLBACK(on_admit), NULL);
    g_signal_connect(dischargeButton, "clicked", G_CALLBACK(on_discharge), NULL);

    occupancyLabel = gtk_label_new("");
    gtk_widget_set_halign(occupancyLabel, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(page), occupancyLabel, FALSE, FALSE, 0);

    store = gtk_list_store_new(NUM_COLS,
                               G_TYPE_INT,     /* ID */
                               G_TYPE_STRING,  /* Patient */
                               G_TYPE_STRING,  /* Ward */
                               G_TYPE_INT,     /* Bed */
                               G_TYPE_STRING,  /* Admitted */
                               G_TYPE_STRING,  /* Discharged */
                               G_TYPE_STRING,  /* Days */
                               G_TYPE_STRING,  /* Cost */
                               G_TYPE_STRING,  /* Status */
                               G_TYPE_STRING); /* Colour (hidden) */

    tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    add_column(tree, "ID", COL_ID);
    add_column(tree, "Patient", COL_PATIENT);
    add_column(tree, "Ward", COL_WARD);
    add_column(tree, "Bed", COL_BED);
    add_column(tree, "Admitted", COL_ADMITTED);
    add_column(tree, "Discharged", COL_DISCHARGED);
    add_column(tree, "Days", COL_DAYS);
    add_column(tree, "Bed charges", COL_COST);
    add_column(tree, "Status", COL_STATUS);

    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), "changed",
                     G_CALLBACK(on_row_selected), NULL);

    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    admissions_refresh_choices();
    admissions_refresh_table();
    return page;
}
