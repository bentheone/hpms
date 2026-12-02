#include <stdio.h>
#include <string.h>
#include "models.h"
#include "dates.h"
#include "history.h"
#include "ui.h"
#include "patients.h"
#include "doctors.h"
#include "appointments.h"



// Columns in the table, as thy hav to be the samee order as the gtk list store

enum {
    COL_ID, COL_PATIENT, COL_DOCTOR, COL_DATE, COL_TIME, COL_STATUS, NUM_COLS
};

#define FIRST_HOUR 8 // first slot starts at 08:00
#define LAST_HOUR 16 // last slot starts at 16:00

static GtkWidget *patientCombo, *doctorCombo, *dateEntry, *hourCombo;
static GtkListStore *store;
static int selectedId = 0;

// Small helpeers

int appointment_find(int id) 
{
    int i;
    for(i = 0; i < hs.appointmentCount; i++)
        if(hs.appointments[i].id == id)
            return i;
    return -1;
}

// Th next free appoointment ID: one more then th biggeest ID used so far

static int next_appointment_id(void)
{
    int i, maxId = 0;
    for(i = 0; i < hs.appointmentCount; i++)
        if(hs.appointments[i].id > maxId)
            maxId = hs.appointments[i].id;
    return maxId + 1;
}

// 1 if th doctor already has scheduled appointmeent on the date and hour

static int doctor_slot_taken(int doctorId, Date date, int hour)
{
    int i;
    for(i=0; i < hs.appointmentCount; i++) {
        Appointment *a = &hs.appointments[i];
        if(a->doctorId == doctorId && a->status == APPT_SCHEDULED && a->hour == hour && date_compare(a->date, date) == 0)
            return 1;
    }
    return 0;
}


// Samee check for the patient

static int patient_slot_taken(int patientId, Date date, int hour)
{
    int i;
    for(i=0; i < hs.appointmentCount; i++) {
        Appointment *a = &hs.appointments[i];
        if(a->patientId == patientId && a->status == APPT_SCHEDULED && a->hour == hour && date_compare(a->date, date) == 0)
            return 1;
    }
    return 0;
}

// Reads hiddn ID of the chosen itm in a dropdown

static int combo_get_id(GtkWidget *combo)
{
    const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
    if(id == NULL)
        return 0;
    return atoi(id);
}


// The patint and docotr dropdpwns

// refills both dropdowns froom hs.patieents and hs.doctors. 

void appointments_refresh_choices(void)
{
    char idText[20];
    char label[120];
    char oldPatient[20] = "", oldDoctor[20] = "";
    int i;

    // Remember the previously selected items, if any
    if(gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)) != NULL)
        g_strlcpy(oldPatient, gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)), sizeof(oldPatient));
    if(gtk_combo_box_get_active_id(GTK_COMBO_BOX(doctorCombo)) != NULL)
        g_strlcpy(oldDoctor, gtk_combo_box_get_active_id(GTK_COMBO_BOX(doctorCombo)), sizeof(oldDoctor));
    
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(patientCombo));
    for ( i = 0; i < hs.patientCount; i++)
    {
        Patient *p = &hs.patients[i];
        sprintf(idText, "%d", p->id);
        sprintf(label, "%s (ID %d)", p->name, p->id);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(patientCombo), idText, label);
    }

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(doctorCombo));
    for ( i = 0; i < hs.doctorCount; i++)
    {
        Doctor *d = &hs.doctors[i];
        sprintf(idText, "%d", d->id);
        sprintf(label, "Dr. %s (ID %d)", d->name, d->id);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(doctorCombo), idText, label);
    }

    // choose the old iteem again, if it still exists
    if(!gtk_combo_box_set_active_id(GTK_COMBO_BOX(patientCombo), oldPatient))
        gtk_combo_box_set_active(GTK_COMBO_BOX(patientCombo), 0);
    if(!gtk_combo_box_set_active_id(GTK_COMBO_BOX(doctorCombo), oldDoctor   ))
        gtk_combo_box_set_active(GTK_COMBO_BOX(doctorCombo), 0);
    
}

// The table

void appointments_refresh_table(void)
{
    GtkTreeIter row;    
    char date[11], time[6], patient[80], doctor[80];
    int i, pos;

    gtk_list_store_clear(store);
    for(i= 0; i < hs.appointmentCount; i++) {
        Appointment *a = &hs.appointments[i];

        date_to_string(a->date, date);
        sprintf(time, "%02d:00", a->hour);


        pos = patient_find(a->patientId);
        if(pos != -1)
            sprintf(patient, "%d - %s", a->patientId, hs.patients[pos].name);
        else
            sprintf(patient, "%d - (removed)", a->patientId);

        pos = doctor_find(a->doctorId);
        if(pos != -1)
            sprintf(doctor, "%d - Dr. %s", a->doctorId, hs.doctors[pos].name);
        else
            sprintf(doctor, "%d - (removed)", a->doctorId); 

        gtk_list_store_append(store, &row);
        gtk_list_store_set(store, &row,
                            COL_ID, a->id,
                            COL_DATE, date,
                            COL_TIME, time,
                            COL_PATIENT, patient,
                            COL_DOCTOR, doctor,
                            COL_STATUS, APPT_STATUS_NAMES[a->status],
                            -1);
    }
}


static void add_column(GtkWidget *tree, const char *title, int colIndex)
{
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(title, renderer,   "text", colIndex, NULL);

    gtk_tree_view_append_column(GTK_TREE_VIEW(tree), column);
}

// Button actions

static void on_book(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Appointment a;
    char text[30], message[200];
    int patientPos, doctorPos, weekday;

    if(hs.appointmentCount == MAX_APPOINTMENTS) {
        ui_message(w, GTK_MESSAGE_ERROR, "The appointment list is full");
        return;
    }

    memset(&a, 0, sizeof(Appointment));

    // Patient and doctor must be selected
    a.patientId = combo_get_id(patientCombo);
    patientPos = patient_find(a.patientId);
    if(patientPos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Choose patient from the list");
        return;
    }

    a.doctorId = combo_get_id(doctorCombo);
    doctorPos = doctor_find(a.doctorId);
    if(doctorPos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Choose doctor from the list");
        return; 
    }

    // Date:not in the past and has format dd-mm-yyyy
    ui_get_text(dateEntry, text, sizeof(text));
    if(!date_parse(text, &a.date)) {
        ui_message(w, GTK_MESSAGE_ERROR, "Enter a valid date in the format dd-mm-yyyy");
        return;
    }
    if(date_compare(a.date, date_today()) < 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "The appointment date cannot be in the past");
        return;
    }

    // The doctor must be available on that day of the week
    weekday = date_weekday(a.date);
    if(!hs.doctors[doctorPos].availableDays[weekday]) {
        sprintf(message, "Dr. %s does not work on %s.", hs.doctors[doctorPos].name, DAY_NAMES[weekday]);
        ui_message(w, GTK_MESSAGE_ERROR, message);
        return;
    }

    // Timesloot must be free
    a.hour = FIRST_HOUR + gtk_combo_box_get_active(GTK_COMBO_BOX(hourCombo));
    if(doctor_slot_taken(a.doctorId, a.date, a.hour)) {
        ui_message(w, GTK_MESSAGE_ERROR, "This doctor already has an appointment at this time.");
        return;
    }
    if(patient_slot_taken(a.patientId, a.date, a.hour)) {
        ui_message(w, GTK_MESSAGE_ERROR, "This patient already has an appointment at this time.");
        return;
    }

    // save it

    a.id = next_appointment_id();
    a.status = APPT_SCHEDULED;
    a.billed = 0;
    hs.appointments[hs.appointmentCount] = a;
    hs.appointmentCount++;  

    date_to_string(a.date, text);
    sprintf(message, "Appointment ID %d booked for %s with Dr. %s on %s at %02d:00", a.id, hs.patients[patientPos].name, hs.doctors[doctorPos].name, text, a.hour);
    history_add("Book", a.patientId, a.doctorId, message);
    appointments_refresh_table();
    gtk_entry_set_text(GTK_ENTRY(dateEntry), "");

    sprintf(message, "Appointment %d booked for %s with Dr. %s at %02d:00. ID %d", a.id, hs.patients[patientPos].name, hs.doctors[doctorPos].name, a.hour, a.id);
    ui_message(w, GTK_MESSAGE_INFO, message);
}


// complete and cancel 

static void on_change_status(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    int newStatus = GPOINTER_TO_INT(data);
    int pos;
    char message[150];

    pos = appointment_find(selectedId);
    if(pos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Select an appointment from the table first.");
        return;
    }
    if(hs.appointments[pos].status != APPT_SCHEDULED) {
        ui_message(w, GTK_MESSAGE_ERROR, "Only scheduled appointments can be completed or cancelled.");
        return;
    }

    sprintf(message, "Change status of appointment ID %d from %s to %s?", hs.appointments[pos].id, APPT_STATUS_NAMES[hs.appointments[pos].status], APPT_STATUS_NAMES[newStatus]);
    if(!ui_confirm(w, message))
        return;
    
    hs.appointments[pos].status = newStatus;
    sprintf(message, "Appointment ID %d marked as %s", selectedId, APPT_STATUS_NAMES[newStatus]);
    history_add(newStatus == APPT_COMPLETED ? "Complete" : "Cancel", hs.appointments[pos].patientId, hs.appointments[pos].doctorId, message);

    appointments_refresh_table();
    ui_message(w, GTK_MESSAGE_INFO, message);
}

static void on_row_selected(GtkTreeSelection *selection, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter row;

    if(gtk_tree_selection_get_selected(selection, &model, &row)) 
        gtk_tree_model_get(model, &row, COL_ID, &selectedId, -1);
    else
        selectedId = 0;
}

// building the tab

GtkWidget *appointments_tab_new(void) 
{
    GtkWidget *page, *grid, *buttons, *bookButton, *completeButton, *cancelButton, *tree, *scroll;
    char hourText[6];
    int h;

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    // Form
    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);

    patientCombo = gtk_combo_box_text_new();
    doctorCombo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(patientCombo,260, -1);
    gtk_widget_set_size_request(doctorCombo,300, -1);
    dateEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(dateEntry), "dd-mm-yyyy");

    hourCombo = gtk_combo_box_text_new();
    for(h = FIRST_HOUR; h <= LAST_HOUR; h++) {
        sprintf(hourText, "%02d:00", h);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(hourCombo), hourText, hourText );
    }

    gtk_combo_box_set_active(GTK_COMBO_BOX(hourCombo), 0);

    ui_add_field(grid, "Patient:", patientCombo, 0, 0);
    ui_add_field(grid, "Doctor:", doctorCombo, 0, 2);
    ui_add_field(grid, "Date:", dateEntry, 1, 0);
    ui_add_field(grid, "Time:", hourCombo, 1, 2);
    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 0);

    // the buttons row
    buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    bookButton = gtk_button_new_with_label("Book Appointment");
    completeButton = gtk_button_new_with_label("Complete Selected");
    cancelButton = gtk_button_new_with_label("Cancel Selected");
    gtk_box_pack_start(GTK_BOX(buttons), bookButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), completeButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), cancelButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), buttons, FALSE, FALSE, 0);


    g_signal_connect(bookButton, "clicked", G_CALLBACK(on_book), NULL);
    g_signal_connect(completeButton, "clicked", G_CALLBACK(on_change_status), GINT_TO_POINTER(APPT_COMPLETED));
    g_signal_connect(cancelButton, "clicked", G_CALLBACK(on_change_status), GINT_TO_POINTER(APPT_CANCELLED));   


    // the table
    store = gtk_list_store_new(NUM_COLS,
                             G_TYPE_INT, 
                             G_TYPE_STRING,
                             G_TYPE_STRING,
                             G_TYPE_STRING,
                             G_TYPE_STRING,
                             G_TYPE_STRING);
    
    tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    add_column(tree, "ID", COL_ID);
    add_column(tree, "Date", COL_DATE);
    add_column(tree, "Time", COL_TIME);
    add_column(tree, "Patient", COL_PATIENT);
    add_column(tree, "Doctor", COL_DOCTOR);
    add_column(tree, "Status", COL_STATUS);

    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), "changed", G_CALLBACK(on_row_selected), NULL);

    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    appointments_refresh_choices();
    appointments_refresh_table();
    return page;

}
