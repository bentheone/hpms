#include <stdio.h>
#include <string.h>
#include "models.h"
#include "history.h"
#include "ui.h"
#include "doctors.h"

enum {
    COL_ID, COL_NAME, COL_SPECIALISATION, COL_FEE, COL_DAYS, NUM_COLS
};



#define SPECIALISATION_COUNT 5

static GtkWidget *idEntry, *nameEntry, *feeEntry, *removeIdEntry;
static GtkWidget *specialisationCombo;
static GtkWidget *dayChecks[7];
static GtkListStore *store;

// Small helpers 

// Position of the doctor with thi ID in hs.doctors, or -1 if there is none

int doctor_find(int id) 
{
    int i;
    for(i = 0; i < hs.doctorCount; i++)
        if(hs.doctors[i].id == id)
            return i;
    return -1;
}

// 1 if the doctor still has at least one scheduled appointment
static int doctor_has_scheduled_appointment(int id)
{
    int i;
    for(i=0;  i < hs.appointmentCount; i++)
        if (hs.appointments[i].doctorId == id && hs.appointments[i].status == APPT_SCHEDULED)
            return 1;
    return 0;
}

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

static void days_to_text(const Doctor *d, char *out, int size)
{
    char shortName[4];
    int i;

    out[0] = '\0';
    for ( i = 0; i < 7; i++)
    {
        if(d->availableDays[i]){
            if (out[0] != '\0')
                g_strlcat(out, ", ", size);
            g_strlcpy(shortName, DAY_NAMES[i], sizeof(shortName));
            g_strlcat(out, shortName, size);
        }
    }
    
}

// The table 

void doctors_refresh_table(void)
{
    GtkTreeIter row;
    char days[60];
    char fee[30];
    int i;

    gtk_list_store_clear(store);
    for(i= 0; i < hs.doctorCount; i++) {
        Doctor *d = &hs.doctors[i];
        days_to_text(d, days, sizeof(days));
        sprintf(fee, "%.0f RWF", d->fee);

        gtk_list_store_append(store, &row);
        gtk_list_store_set(store, &row, 
                            COL_ID, d->id,
                        COL_NAME, d->name,
                    COL_SPECIALISATION, SPECIALIZATION_NAMES[d->specialisation],
                    COL_FEE, fee,
                    COL_DAYS, days,
                    -1);
    }
}

static void add_column(GtkWidget *tree, const char *title, int colIndex)
{
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(title, renderer, "text", colIndex, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tree), column);
}

// Buttons

static void clear_form(void)
{
    int i;
    gtk_entry_set_text(GTK_ENTRY(idEntry), "");
    gtk_entry_set_text(GTK_ENTRY(nameEntry), "");
    gtk_entry_set_text(GTK_ENTRY(feeEntry), "");

    for(i=0; i<7; i++)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(dayChecks[i]), FALSE);

}


static void on_add_doctor(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Doctor d;
    int id, i, dayCount = 0;
    char message[150];

    // 1. ID must be positive and unique
    if(!read_int(idEntry, &id) || id <= 0){
        ui_message(w, GTK_MESSAGE_ERROR, "Doctor ID must be a positive number. ");
        return;
    }

    if(doctor_find(id) != -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "This doctor ID already exists. IDs must be unique.");
        return;
    }

    if(hs.doctorCount == MAX_DOCTORS) {
        ui_message(w, GTK_MESSAGE_ERROR, "The doctor list is full");
        return;
    }

    memset(&d, 0, sizeof(d));
    d.id = id;

    // 2. Name can not be empty
    ui_get_text(nameEntry, d.name, sizeof(d.name));
    if(d.name[0] == '\0'){
        ui_message(w, GTK_MESSAGE_ERROR, "Doctor name cannot be empty.");
        return;
    }

    // Fee must be greater than zero
    if(!read_double(feeEntry, &d.fee) || d.fee <= 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "Consultation fee must be a number greater than 0.");
        return;
    }

    // Available days at least one must be ticked
    for(i = 0; i < 7; i++ ) {
        d.availableDays[i] = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(dayChecks[i]));
        if(d.availableDays[i]){
            dayCount++;
        }
    }
    if(dayCount == 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "Choose at least one available day.");
        return;
    }

    d.specialisation = gtk_combo_box_get_active(GTK_COMBO_BOX(specialisationCombo));

    // save , reecord in history , refresh comfirm

    hs.doctors[hs.doctorCount] = d;
    hs.doctorCount++;

    sprintf(message, "Added Dr. %s (%s)", d.name, SPECIALIZATION_NAMES[d.specialisation]);
    history_add("Add Doctor", 0, d.id, message);
    doctors_refresh_table();
    clear_form();

    sprintf(message, "Dr. %s (ID %d) was saved successfully", d.name, d.id);
    ui_message(w, GTK_MESSAGE_INFO, message);
}

static void on_remove_doctor(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    int id, pos, i;
    char message[150];

    if(!read_int(removeIdEntry, &id)) {
        ui_message(w, GTK_MESSAGE_ERROR, "Enter the ID of the doctor to remove.");
        return;
    }

    pos = doctor_find(id);
    if(pos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "No doctor has this ID.");
        return;
    }
    if (doctor_has_scheduled_appointment(id)) {
        ui_message(w, GTK_MESSAGE_ERROR, "This doctor still has scheduled appointments and can not be removed.");
        return;
    }
    sprintf(message, "Remove Dr. %s (ID %d)? This cannot be undone.", hs.doctors[pos].name, id);
    if(!ui_confirm(w, message))
        return;

    sprintf(message, "Removed Dr. %s", hs.doctors[pos].name);

    for(i = pos; i < hs.doctorCount - 1; i++)
        hs.doctors[i] = hs.doctors[i + 1];
    hs.doctorCount--;

    history_add("Remove Doctor", 0, id, message);
    doctors_refresh_table();
    gtk_entry_set_text(GTK_ENTRY(removeIdEntry), "");
    ui_message(w, GTK_MESSAGE_INFO, "Doctor removed.");

}

static void on_row_selected(GtkTreeSelection *selection, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter row;
    int id;
    char text[20];

    if(gtk_tree_selection_get_selected(selection, &model, &row)) {
        gtk_tree_model_get(model, &row, COL_ID, &id, -1);
        sprintf(text, "%d", id);
        gtk_entry_set_text(GTK_ENTRY(removeIdEntry), text);
    }
}

// Building the tab

GtkWidget *doctors_tab_new(void)
{
    GtkWidget *page, *grid, *daysBox, *buttons, *addButton, *removeButton, *tree, *scroll;
    GtkWidget *daysLabel;
    char shortName[4];
    int i;

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    // the form:  a grid with labels and fields
    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    
    idEntry = gtk_entry_new();
    nameEntry = gtk_entry_new();
    feeEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(feeEntry), "e.g 15000");
    specialisationCombo = ui_combo_new(SPECIALIZATION_NAMES, SPECIALISATION_COUNT);

    ui_add_field(grid, "Doctor ID:", idEntry, 0, 0);
    ui_add_field(grid, "Full name:", nameEntry, 0, 2);
    ui_add_field(grid, "Specialisation:", specialisationCombo, 1, 0);
    ui_add_field(grid, "Consultation Fee:", feeEntry, 1, 2);

    // the 7 days checkbozed side by side in horizontal box
    daysBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    for(i = 0; i < 7; i++) {
        g_strlcpy(shortName, DAY_NAMES[i], sizeof(shortName));
        dayChecks[i] = gtk_check_button_new_with_label(shortName);
        gtk_box_pack_start(GTK_BOX(daysBox), dayChecks[i], FALSE, FALSE, 0);
    }
   
    daysLabel = gtk_label_new("Available Days:");
    gtk_widget_set_halign(daysLabel, GTK_ALIGN_END);
    gtk_grid_attach(GTK_GRID(grid), daysLabel, 0,2,1,1);
    gtk_grid_attach(GTK_GRID(grid), daysBox, 1,2,3,1);

    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 0);

    //buttons
    buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    addButton = gtk_button_new_with_label("Add Doctor");
    removeIdEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(removeIdEntry), "Doctor ID");
    removeButton = gtk_button_new_with_label("Remove Doctor");

    gtk_box_pack_start(GTK_BOX(buttons), addButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), removeButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), removeIdEntry, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), buttons, FALSE, FALSE, 0);

    g_signal_connect(addButton, "clicked", G_CALLBACK(on_add_doctor), NULL);
    g_signal_connect(removeButton, "clicked", G_CALLBACK(on_remove_doctor), NULL);



    // table
    store = gtk_list_store_new(NUM_COLS,
                                G_TYPE_INT,
                                G_TYPE_STRING,
                                G_TYPE_STRING,
                                G_TYPE_STRING,
                                G_TYPE_STRING
                                );
    tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    add_column(tree, "ID", COL_ID);
    add_column(tree, "Name", COL_NAME);
    add_column(tree, "Specialisation", COL_SPECIALISATION);
    add_column(tree, "Fee", COL_FEE);
    add_column(tree, "Available days", COL_DAYS);

    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), "changed", G_CALLBACK(on_row_selected), NULL);
    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    doctors_refresh_table();
    return page;




}