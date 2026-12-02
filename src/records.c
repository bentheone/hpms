#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "models.h"
#include "dates.h"
#include "history.h"
#include "ui.h"
#include "patients.h"
#include "doctors.h"
#include "appointments.h"
#include "records.h"

enum {
    COL_ID, COL_DATE, COL_PATIENT, COL_DOCTOR, COL_DIAGNOSIS, COL_MEDICINES, COL_COST, COL_FOLLOWUP, NUM_COLS
};

static GtkWidget *appointmentCombo, *symptomsEntry, *diagnosisEntry, *followUpEntry;
static GtkWidget *filterCombo;
static GtkWidget *medName[MAX_MEDICINES], *medDosage[MAX_MEDICINES];
static GtkWidget *medDays[MAX_MEDICINES], *medPrice[MAX_MEDICINES];
static GtkListStore *store;

// Small helpers 
static int read_int(GtkWidget *entry, int *value)
{
    char text[20];
    char extra;
    ui_get_text(entry, text, sizeof(text));
    return sscanf(text, "%d%c", value, &extra) == 1;
}

static int read_double(GtkWidget *entry, double *value)
{
    char text[30];
    char extra;
    ui_get_text(entry, text, sizeof(text));
    return sscanf(text, "%lf%c", value, &extra) == 1;
}

static int combo_get_id(GtkWidget *combo)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
    if (id == NULL)
        return 0;
    return atoi(id);
}

/* 1 if a medical record already exists for this appointment */
static int appointment_has_record(int appointmentId)
{
    int i;
    for (i = 0; i < hs.recordCount; i++)
        if (hs.records[i].appointmentId == appointmentId)
            return 1;
    return 0;
}


static int next_record_id(void)
{
    int i, maxId = 0;
    for (i = 0; i < hs.recordCount; i++)
        if (hs.records[i].id > maxId)
            maxId = hs.records[i].id;
    return maxId + 1;
}
// sum of the prices of all medicines in a record
double record_medicine_total(int recordPos)
{
    MedicalRecord *r = &hs.records[recordPos];
    double total = 0;
    int i;
    for (i = 0; i < r->medicineCount; i++)
        total += r->medicines[i].price;
    return total;
}


// name of patient / doctor for display or removed

static const char *patient_name(int id)
{
    int pos = patient_find(id);
    return pos == -1 ? "(removed)" : hs.patients[pos].name;
}

static const char *doctor_name(int id)
{
    int pos = doctor_find(id);
    return pos == -1 ? "(removed)" : hs.doctors[pos].name;
}


// the dropdowns

// appointment dropdown: only completed appointments that have no recoord yet

void records_refresh_choices(void)
{
    char idText[20], label[160], date[11];
    char oldAppointment[20] = "", oldFilter[20] = "";
    int i;

    if (gtk_combo_box_get_active_id(GTK_COMBO_BOX(appointmentCombo)) != NULL)
        g_strlcpy(oldAppointment, gtk_combo_box_get_active_id(GTK_COMBO_BOX(appointmentCombo)), sizeof(oldAppointment));
    if (gtk_combo_box_get_active_id(GTK_COMBO_BOX(filterCombo)) != NULL)
        g_strlcpy(oldFilter, gtk_combo_box_get_active_id(GTK_COMBO_BOX(filterCombo)), sizeof(oldFilter));

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(appointmentCombo));
    for (i = 0; i < hs.appointmentCount; i++)
    {
        Appointment *a = &hs.appointments[i];
        if (a->status != APPT_COMPLETED)
            continue;
        if (appointment_has_record(a->id))
            continue;
        date_to_string(a->date, date);
        sprintf(idText, "%d", a->id);
        sprintf(label, "ID %d - %s with Dr. %s on %s at %02d:00", a->id, patient_name(a->patientId), doctor_name(a->doctorId), date, a->hour);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(appointmentCombo), idText, label);
    }

    // block the " changed " signal while refilling so the table is not redrawn for every item we add
    g_signal_handlers_block_by_func(filterCombo, G_CALLBACK(records_refresh_table), NULL);
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(filterCombo));
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(filterCombo), "0", "All patients");
    for (i = 0; i < hs.patientCount; i++)
    {
        Patient *p = &hs.patients[i];
        sprintf(idText, "%d", p->id);
        sprintf(label, "%s (ID %d)", p->name, p->id);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(filterCombo), idText, label);
    }
    g_signal_handlers_unblock_by_func(filterCombo, G_CALLBACK(records_refresh_table), NULL);

    if(!gtk_combo_box_set_active_id(GTK_COMBO_BOX(appointmentCombo), oldAppointment))
        gtk_combo_box_set_active(GTK_COMBO_BOX(appointmentCombo), 0);
    if(!gtk_combo_box_set_active_id(GTK_COMBO_BOX(filterCombo), oldFilter))
        gtk_combo_box_set_active(GTK_COMBO_BOX(filterCombo), 0);
}



// the table

// show every record or only one patient if the patient is chosen int he filter dropdown
void records_refresh_table(void)
{
    GtkTreeIter row;
    char date[11], followUp[11], meds[200], cost[30], patient[80], doctor[80];
    int filterId = combo_get_id(filterCombo);
    int i, m;

    gtk_list_store_clear(store);
    for ( i = hs.recordCount - 1; i >= 0; i--)
    {
        MedicalRecord *r = &hs.records[i];
        if (filterId !=0 && r->patientId != filterId)
            continue;

        date_to_string(r->visitDate, date);
        if (r->followUp.day == 0)
            strcpy(followUp, "-");
        else
            date_to_string(r->followUp, followUp);

        // Amoxicillin 500mg x 7d, Paracetamol 1g x5d

        meds[0] = '\0';
        for (m = 0; m < r->medicineCount; m++)
        {
            char one[100];
            sprintf(one, "%s%s %s x%dd", m > 0 ? ", ": "",  r->medicines[m].name, r->medicines[m].dosage, r->medicines[m].days);
            g_strlcat(meds, one, sizeof(meds));

        }

        if(r->medicineCount == 0)
            strcpy(meds, "-");
        
        sprintf(cost, "%.0f RWF", record_medicine_total(i));
        sprintf(patient, "%d - %s", r->patientId, patient_name(r->patientId));
        {
            int a = appointment_find(r->appointmentId);
            sprintf(doctor, "Dr. %s", a == -1 ? "?" : doctor_name(hs.appointments[a].doctorId));
        }

        gtk_list_store_append(store, &row);
        gtk_list_store_set(store, &row,
                            COL_ID, r->id,
                            COL_DATE, date,
                            COL_PATIENT, patient,
                            COL_DOCTOR, doctor,
                            COL_DIAGNOSIS, r->diagnosis,
                            COL_MEDICINES, meds,
                            COL_COST, cost,
                            COL_FOLLOWUP, followUp,
                            -1);
    }

    
    
}

static void add_column(GtkWidget *tree, const char *title, int colIndex)
{
   GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
   GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(
    title, renderer, "text", colIndex, NULL
   );
   gtk_tree_view_column_set_resizable(column, TRUE);
   gtk_tree_view_append_column(GTK_TREE_VIEW(tree), column);

}

// Button action

static void clear_form(void)
{
    int m;
    gtk_entry_set_text(GTK_ENTRY(symptomsEntry), "");
    gtk_entry_set_text(GTK_ENTRY(diagnosisEntry), "");
    gtk_entry_set_text(GTK_ENTRY(followUpEntry), "");
    for (m = 0; m < MAX_MEDICINES; m++) {
        gtk_entry_set_text(GTK_ENTRY(medName[m]), "");
        gtk_entry_set_text(GTK_ENTRY(medDosage[m]), "");
        gtk_entry_set_text(GTK_ENTRY(medDays[m]), "");
        gtk_entry_set_text(GTK_ENTRY(medPrice[m]), "");
    }
}

static void on_save_record(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    MedicalRecord r;
    Medicine *med;
    char text[30], message[200];
    int apptPos, m;

    if (hs.recordCount == MAX_RECORDS) {
        ui_message(w, GTK_MESSAGE_ERROR, "The medical records list is full.");
        return;
    }

    memset(&r, 0, sizeof(r));

    /* 1. A completed appointment must be chosen */
    r.appointmentId = combo_get_id(appointmentCombo);
    apptPos = appointment_find(r.appointmentId);
    if (apptPos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR,
                   "Choose a completed appointment. (Mark it Completed in the Appointments tab first.)");
        return;
    }
    r.patientId = hs.appointments[apptPos].patientId;
    r.visitDate = hs.appointments[apptPos].date;      /* the visit happened on the appointment day */

    /* 2. Symptoms and diagnosis */
    ui_get_text(symptomsEntry, r.symptoms, sizeof(r.symptoms));
    ui_get_text(diagnosisEntry, r.diagnosis, sizeof(r.diagnosis));
    if (r.diagnosis[0] == '\0') {
        ui_message(w, GTK_MESSAGE_ERROR, "Diagnosis cannot be empty.");
        return;
    }

    /* 3. Medicines: a row is used only if its name is filled in */
    for (m = 0; m < MAX_MEDICINES; m++) {
        med = &r.medicines[r.medicineCount];
        ui_get_text(medName[m], med->name, sizeof(med->name));
        if (med->name[0] == '\0')
            continue;                                  /* empty row: skip it */

        ui_get_text(medDosage[m], med->dosage, sizeof(med->dosage));
        if (med->dosage[0] == '\0') {
            sprintf(message, "Enter the dosage for %s.", med->name);
            ui_message(w, GTK_MESSAGE_ERROR, message);
            return;
        }
        if (!read_int(medDays[m], &med->days) || med->days <= 0) {
            sprintf(message, "Days for %s must be a whole number greater than 0.", med->name);
            ui_message(w, GTK_MESSAGE_ERROR, message);
            return;
        }
        if (!read_double(medPrice[m], &med->price) || med->price < 0) {
            sprintf(message, "Price for %s must be a number (0 or more).", med->name);
            ui_message(w, GTK_MESSAGE_ERROR, message);
            return;
        }
        r.medicineCount++;
    }

    /* 4. Follow-up date is optional, but if given it must come after the visit */
    ui_get_text(followUpEntry, text, sizeof(text));
    if (text[0] != '\0') {
        if (!date_parse(text, &r.followUp)) {
            ui_message(w, GTK_MESSAGE_ERROR, "Follow-up date must be a real date written as dd-mm-yyyy.");
            return;
        }
        if (date_compare(r.followUp, r.visitDate) <= 0) {
            ui_message(w, GTK_MESSAGE_ERROR, "Follow-up date must be after the visit date.");
            return;
        }
    }

    /* 5. Save */
    r.id = next_record_id();
    r.billed = 0;
    hs.records[hs.recordCount] = r;
    hs.recordCount++;

    sprintf(message, "Record %d: %s (%d medicine(s))", r.id, r.diagnosis, r.medicineCount);
    history_add("Visit", r.patientId, hs.appointments[apptPos].doctorId, message);

    clear_form();
    records_refresh_choices();     /* this appointment now has a record: remove it from the list */
    records_refresh_table();

    sprintf(message, "Medical record %d saved for %s.", r.id, patient_name(r.patientId));
    ui_message(w, GTK_MESSAGE_INFO, message);
}

/* ---------- Building the tab ---------- */

GtkWidget *records_tab_new(void)
{
    GtkWidget *page, *grid, *medGrid, *medFrame, *saveButton, *filterBox, *tree, *scroll;
    const char *headers[] = { "Medicine", "Dosage", "Days", "Price (RWF)" };
    int m, c;

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    /* The visit form */
    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);

    appointmentCombo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(appointmentCombo, 420, -1);
    symptomsEntry  = gtk_entry_new();
    diagnosisEntry = gtk_entry_new();
    followUpEntry  = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(followUpEntry), "dd-mm-yyyy (optional)");

    ui_add_field(grid, "Appointment:", appointmentCombo, 0, 0);
    ui_add_field(grid, "Symptoms:", symptomsEntry, 1, 0);
    ui_add_field(grid, "Diagnosis:", diagnosisEntry, 2, 0);
    ui_add_field(grid, "Follow-up date:", followUpEntry, 3, 0);
    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 0);

    /* The medicines: a small grid with a header row and MAX_MEDICINES rows of entries,
       inside a frame (a box with a border and a title) */
    medGrid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(medGrid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(medGrid), 8);
    gtk_container_set_border_width(GTK_CONTAINER(medGrid), 6);
    for (c = 0; c < 4; c++)
        gtk_grid_attach(GTK_GRID(medGrid), gtk_label_new(headers[c]), c, 0, 1, 1);
    for (m = 0; m < MAX_MEDICINES; m++) {
        medName[m]   = gtk_entry_new();
        medDosage[m] = gtk_entry_new();
        medDays[m]   = gtk_entry_new();
        medPrice[m]  = gtk_entry_new();
        gtk_entry_set_width_chars(GTK_ENTRY(medDays[m]), 5);
        gtk_entry_set_placeholder_text(GTK_ENTRY(medDosage[m]), "e.g. 500mg 3x/day");
        gtk_grid_attach(GTK_GRID(medGrid), medName[m],   0, m + 1, 1, 1);
        gtk_grid_attach(GTK_GRID(medGrid), medDosage[m], 1, m + 1, 1, 1);
        gtk_grid_attach(GTK_GRID(medGrid), medDays[m],   2, m + 1, 1, 1);
        gtk_grid_attach(GTK_GRID(medGrid), medPrice[m],  3, m + 1, 1, 1);
    }
    medFrame = gtk_frame_new("Medicines (leave a row empty if not needed)");
    gtk_container_add(GTK_CONTAINER(medFrame), medGrid);
    gtk_box_pack_start(GTK_BOX(page), medFrame, FALSE, FALSE, 0);

    /* Save button + history filter on the same row */
    filterBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    saveButton = gtk_button_new_with_label("Save Medical Record");
    filterCombo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(filterCombo, 240, -1);
    gtk_box_pack_start(GTK_BOX(filterBox), saveButton, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(filterBox), filterCombo, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(filterBox), gtk_label_new("Show history of:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), filterBox, FALSE, FALSE, 0);

    g_signal_connect(saveButton, "clicked", G_CALLBACK(on_save_record), NULL);
    /* records_refresh_table takes no arguments, so we use g_signal_connect_swapped:
       GTK calls it without passing the combo, which is exactly what we want */
    g_signal_connect_swapped(filterCombo, "changed", G_CALLBACK(records_refresh_table), NULL);

    /* The history table */
    store = gtk_list_store_new(NUM_COLS,
                               G_TYPE_INT,     /* ID */
                               G_TYPE_STRING,  /* Visit date */
                               G_TYPE_STRING,  /* Patient */
                               G_TYPE_STRING,  /* Doctor */
                               G_TYPE_STRING,  /* Diagnosis */
                               G_TYPE_STRING,  /* Medicines */
                               G_TYPE_STRING,  /* Medicine cost */
                               G_TYPE_STRING); /* Follow-up */

    tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    add_column(tree, "ID", COL_ID);
    add_column(tree, "Visit date", COL_DATE);
    add_column(tree, "Patient", COL_PATIENT);
    add_column(tree, "Doctor", COL_DOCTOR);
    add_column(tree, "Diagnosis", COL_DIAGNOSIS);
    add_column(tree, "Medicines", COL_MEDICINES);
    add_column(tree, "Medicine cost", COL_COST);
    add_column(tree, "Follow-up", COL_FOLLOWUP);

    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    records_refresh_choices();
    records_refresh_table();
    return page;
}
