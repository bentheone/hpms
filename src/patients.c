#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "models.h"
#include "dates.h"
#include "history.h"
#include "rwanda.h"
#include "ui.h"
#include "patients.h"


// columns of the patients table> The last two are hidden: they hold the color and the boldness of each row

enum {
    COL_ID, COL_NAME, COL_AGE, COL_GENDER, COL_PHONE, COL_BLOOD, COL_INSUARANCE, COL_STATUS, COL_COLOR, COL_WEIGHT, NUM_COLS
};

static const char *GENDERS[] = {"Male", "Female"};
static const char *BLOOD_GROUPS[] = {"A+", "A-", "B+", "B-", "AB+", "AB-", "O+", "O-"};

static GtkWidget *idEntry, *nameEntry, *dobEntry, *phoneEntry;
static GtkWidget *allergiesEntry, *emergencyEntry, *removedIdEntry;
static GtkWidget *genderCombo, *bloodCombo, *insuaranceCombo;
static GtkWidget *districtCombo, *sectorCombo;
static GtkListStore *store;

// Small helpers
// Position of the patient with this ID in hs,patients or -1 if there is none

int patient_find(int id)
{
    int i;
    for(i = 0; i < hs.patientCount; i++ )
        if(hs.patients[i].id == id)
            return i;
    return -1;
}


// 1 if the patient has at leat one bill that is not paid yet

int patient_has_unpaid_bill(int id)
{
    int i;
    for ( i = 0; i < hs.billCount; i++)
        if(hs.bills[i].patientId == id && hs.bills[i].paid == 0)
            return 1;
    return 0;
}

static int patient_has_scheduled_appointment(int id)
{
    int i;
    for(i=0;  i < hs.appointmentCount; i++)
        if (hs.appointments[i].patientId == id && hs.appointments[i].status == APPT_SCHEDULED)
            return 1;
    return 0;
}

// 1 if text is not empty and every character is a digit
static int is_all_digits(const char *text)
{
    if(*text == '\0')
        return 0;
    while(*text != '\0') {
        if(!isdigit((unsigned char)*text))
            return 0;
        text++;
    }

    return 1;
}

// Reads a whole number from an entry. Returns 1 if the text was a valid number

static int reaad_int(GtkWidget *entry, int *value)
{
    char text[20];
    char extra;
    ui_get_text(entry, text, sizeof(text));
    return sscanf(text, "%d%c", value, &extra) == 1;
}

// The table

// Clears the table and addds one row per patient, with the right coloour and weight

void patients_refresh_table(void)
{
    GtkTreeIter row;
    int i;

    gtk_list_store_clear(store);

    for ( i = 0; i < hs.patientCount; i++)
    {
        Patient *p = &hs.patients[i];
        const char *color = NULL;
        int weight = PANGO_WEIGHT_NORMAL;

        if (p->status == STATUS_ADMITTED)
            color = "red";
        else if (p->allergies[0] != '\0')
            color = "orange";

        if(patient_has_unpaid_bill(p->id))
            weight = PANGO_WEIGHT_BOLD;

        gtk_list_store_append(store, &row);
        gtk_list_store_set(store, &row,
                            COL_ID, p->id,
                            COL_NAME, p->name,
                            COL_AGE, date_age(p->dob),
                            COL_GENDER, GENDERS[p->gender],
                            COL_PHONE, p->phone,
                            COL_BLOOD, p->bloodGroup,
                            COL_INSUARANCE, INSUARANCE_NAMES[p->insuarance],
                            COL_STATUS, STATUS_NAMES[p->status],
                            COL_COLOR, color,
                            COL_WEIGHT, weight,
                            -1);
    }
    
}


// Adds one visiblee column to the table. Every column takees its color and weeeight froom the hidden coolumn, so a wholee row is colored the same way.

static void add_column(GtkWidget *tree, const char *title, int colIndex)
{
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column  = gtk_tree_view_column_new_with_attributes(
        title, renderer,
        "text", colIndex,
        "foreground", COL_COLOR,
        "weight", COL_WEIGHT,
        NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tree), column);



}

// Buttons actions

// When a distric is chosen, show only taht district's sectors

static void on_district_changed(GtkComboBox *combo, gpointer data)
{
    int d = gtk_combo_box_get_active(combo);
    int i;
    

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(sectorCombo));
    for(i=0; i< SECTOR_COUNTS[d]; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(sectorCombo), SECTORS[d][i]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(sectorCombo),0);
}




// Empties the form after successfull save

static void clear_form(void)
{
    gtk_entry_set_text(GTK_ENTRY(idEntry), "");
    gtk_entry_set_text(GTK_ENTRY(nameEntry), "");
    gtk_entry_set_text(GTK_ENTRY(dobEntry), "");
    gtk_entry_set_text(GTK_ENTRY(phoneEntry), "");
    gtk_entry_set_text(GTK_ENTRY(allergiesEntry), "");
    gtk_entry_set_text(GTK_ENTRY(emergencyEntry), "");
    
}

// "Add Patient": validate the form , the save the new patient

static void on_add_patient(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Patient p;
    int id;
    char text[100];
    char message[150];
    char *sector;

    if (!reaad_int(idEntry, &id) || id <= 0){
        ui_message(w, GTK_MESSAGE_ERROR, "Patient ID must be a positive number ");
        return;
    }
    if (patient_find(id) != -1){
        ui_message(w,GTK_MESSAGE_ERROR, "This patient ID already exists. IDs must be unique");
        return;
    }
    if(hs.patientCount == MAX_PATIENTS) {
        ui_message(w, GTK_MESSAGE_ERROR, "The patient list is full.");
        return;
    }

    memset(&p, 0, sizeof(p));
    p.id = id;

    // Name cannot be empty

    ui_get_text(nameEntry, p.name, sizeof(p.name));
    if (p.name[0] == '\0') {
        ui_message(w, GTK_MESSAGE_ERROR, "Full name cannot be empty");
        return;
    }

    // Date of birth: a real date not in the future
    ui_get_text(dobEntry, text, sizeof(text));
    if(!date_parse(text, &p.dob)) {
        ui_message(w, GTK_MESSAGE_ERROR, "Date of birth must be real date written as dd-mm-yyyy");
        return;
    }
    if(date_compare(p.dob, date_today()) > 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "Date of birth cannot be in the future.");
        return;
    }

    // Phone can only be digits and no more than 10 of them
    ui_get_text(phoneEntry, p.phone, sizeof(p.phone));
    if(!is_all_digits(p.phone)) {
        ui_message(w, GTK_MESSAGE_ERROR, "Phone number must contain digits only.");
        return;

    }

    if (strlen(p.phone) > 10) {
        ui_message(w, GTK_MESSAGE_ERROR, "Phone number can not be longer than 10 digits.");
        return;
    }

    

    p.gender = gtk_combo_box_get_active(GTK_COMBO_BOX(genderCombo));
    p.insuarance = gtk_combo_box_get_active(GTK_COMBO_BOX(insuaranceCombo));

    g_strlcpy(p.bloodGroup, 
        BLOOD_GROUPS[gtk_combo_box_get_active(GTK_COMBO_BOX(bloodCombo))], sizeof(p.bloodGroup));
    g_strlcpy(p.address.district,
                DISTRICTS[gtk_combo_box_get_active(GTK_COMBO_BOX(districtCombo))],
            sizeof(p.address.district));
    sector = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(sectorCombo));
    g_strlcpy(p.address.sector, sector, sizeof(p.address.sector));
    g_free(sector);
    ui_get_text(allergiesEntry, p.allergies, sizeof(p.allergies));
    ui_get_text(emergencyEntry, p.emergencyContact, sizeof(p.emergencyContact));
    p.status = STATUS_OUTPATIENT;


    // Save it, record it in the history refresh comfirm

    hs.patients[hs.patientCount] = p;
    hs.patientCount++;

    sprintf(message, "Registered %s", p.name);
    history_add("Register", p.id, 0, message);

    patients_refresh_table();
    clear_form();

    sprintf(message, "Patient %s (ID %d) was saved successfully.", p.name, p.id);
    ui_message(w, GTK_MESSAGE_INFO, message);

}



static void on_remove_patient(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    int id, pos, i;
    char message[150];

    if(!reaad_int(removedIdEntry, &id)){
        ui_message(w, GTK_MESSAGE_ERROR, "Enter the ID of the patient to remove. ");
        return;
    }

    pos = patient_find(id);
    if (pos == -1)
    {
        ui_message(w, GTK_MESSAGE_ERROR, "No patient has this ID.");
        return;
    }
    
    if(patient_has_unpaid_bill(id)) {
        ui_message(w, GTK_MESSAGE_ERROR, "This patient has an unpaid bill and cannot be removed.");
        return;
    }

    if(patient_has_scheduled_appointment(id)) {
        ui_message(w, GTK_MESSAGE_ERROR, "This patient has a scheduled appointment and can not be removed");
        return;
    }

    if(hs.patients[pos].status == STATUS_ADMITTED) {
        ui_message(w, GTK_MESSAGE_ERROR, "This patient is currently admitted and can not be removed");
        return;
    }

    sprintf(message, "Remove %s (ID %d)? This cannot be undone. ", hs.patients[pos].name, id);

    if(!ui_confirm(w, message))
        return;

    sprintf(message, "Removed %s", hs.patients[pos].name);

    // Delete by moving every later patient one place up

    for(i= pos; i<hs.patientCount -1; i++)
        hs.patients[i] = hs.patients[i + 1];
    hs.patientCount--;

    history_add("Remove", id, 0, message);
    patients_refresh_table();
    gtk_entry_set_text(GTK_ENTRY(removedIdEntry), "");
    ui_message(w, GTK_MESSAGE_INFO, "Patient removed.");
}


// clicking row copies its id into the "remove box", to save typing


static void on_row_selected(GtkTreeSelection *selection, gpointer data)
{
    GtkTreeModel *model;
    GtkTreeIter row;
    int id;
    char text[20];

    if(gtk_tree_selection_get_selected(selection, &model, &row)) {
        gtk_tree_model_get(model, &row, COL_ID, &id, -1);
        sprintf(text, "%d", id);
        gtk_entry_set_text(GTK_ENTRY(removedIdEntry), text);
    }
}


// Building the tab

GtkWidget *patients_tab_new(void)
{
    GtkWidget *page, *grid, *buttons, *addButton, *removeButton, *tree, *scroll;

    // The page: everything stacked from top to bottom, 10 pixels apart
    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    // The form: a grid of label + field pairs, two pairs per row

    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);

    idEntry = gtk_entry_new();
    nameEntry = gtk_entry_new();
    dobEntry = gtk_entry_new();
    phoneEntry = gtk_entry_new();
    allergiesEntry = gtk_entry_new();
    emergencyEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(dobEntry), "dd-mm-yyyy");
    gtk_entry_set_placeholder_text(GTK_ENTRY(allergiesEntry), "Leave empty if none");
    genderCombo = ui_combo_new(GENDERS, 2);
    bloodCombo = ui_combo_new(BLOOD_GROUPS,8);
    insuaranceCombo = ui_combo_new(INSUARANCE_NAMES, 3);
    districtCombo = ui_combo_new(DISTRICTS, DISTRICT_COUNT);
    sectorCombo = gtk_combo_box_text_new();

    ui_add_field(grid, "Patient ID:", idEntry, 0, 0);
    ui_add_field(grid, "Full name:", nameEntry, 0, 2);
    ui_add_field(grid, "Date of Birth:", dobEntry, 1, 0);
    ui_add_field(grid, "Gender:", genderCombo, 1, 2);
    ui_add_field(grid, "Phone:", phoneEntry, 2, 0);
    ui_add_field(grid, "Blood Group:", bloodCombo, 2, 2);
    ui_add_field(grid, "District:", districtCombo, 3, 0);
    ui_add_field(grid, "Sector:", sectorCombo, 3, 2);
    ui_add_field(grid, "Allergies:", allergiesEntry, 4, 0);
    ui_add_field(grid, "Emergency Contact:", emergencyEntry, 4, 2);
    ui_add_field(grid, "Insurance:", insuaranceCombo, 5, 0);



    // Fill the sector list for the first district, and refill it in eevery change

    g_signal_connect(districtCombo, "changed", G_CALLBACK(on_district_changed), NULL);
    on_district_changed(GTK_COMBO_BOX(districtCombo), NULL);

    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 0);

    buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    addButton = gtk_button_new_with_label("Add Patient");
    removedIdEntry  = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(removedIdEntry), "Patient ID");
    removeButton = gtk_button_new_with_label("Remove Patient");

    gtk_box_pack_start(GTK_BOX(buttons), addButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), removeButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), removedIdEntry, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), buttons, FALSE, FALSE, 0);


    g_signal_connect(addButton, "clicked", G_CALLBACK(on_add_patient), NULL);
    g_signal_connect(removeButton, "clicked", G_CALLBACK(on_remove_patient), NULL);

    // the table

    store = gtk_list_store_new(
        NUM_COLS,
        G_TYPE_INT, // ID
        G_TYPE_STRING, // name
        G_TYPE_INT, // Age
        G_TYPE_STRING, // Gender
        G_TYPE_STRING, // Phone
        G_TYPE_STRING, // Blood
        G_TYPE_STRING, // Insurance
        G_TYPE_STRING, // Status
        G_TYPE_STRING, // Color (hidden)
        G_TYPE_INT //weight (hidden)
    );

    tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    add_column(tree, "ID", COL_ID);
    add_column(tree, "Name", COL_NAME);
    add_column(tree, "Age", COL_AGE);
    add_column(tree, "Gender", COL_GENDER);
    add_column(tree, "Phone", COL_PHONE);
    add_column(tree, "Blood group", COL_BLOOD);
    add_column(tree, "Insurance", COL_INSUARANCE);
    add_column(tree, "Status", COL_STATUS);

    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), "changed", G_CALLBACK(on_row_selected), NULL);

    // put the table in ascrollablee area that takes all the remaining
    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    patients_refresh_table();
    return page;


}