/*
 * billing.c - Phase 7: build a bill from everything a patient has not paid for yet
 * (consultations + bed days + medicines + lab), apply insurance, show it in a
 * pop-up, save it as Paid or Unpaid, give discounts and export receipts.
 *
 * Review tags: [NEW CONCEPT]  [RULE]  [RENDER]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "models.h"
#include "dates.h"
#include "history.h"
#include "ui.h"
#include "patients.h"
#include "doctors.h"
#include "records.h"
#include "admissions.h"
#include "billing.h"

#define EXPORT_FOLDER "exports"

/* [RULE] Share of the bill paid by insurance, in the same order as INSUARANCE_NAMES:
   None = 0%, Public = 50%, Private = 80%. Change the numbers here if your
   lecturer gives other rates. */
static const double INSURANCE_RATES[] = { 0.0, 0.50, 0.80 };

/* [RULE] Allowed discount reasons and limits */
static const char *DISCOUNT_REASONS[] = { "Senior citizen", "Staff member", "Financial hardship", "Loyal patient" };
#define DISCOUNT_REASON_COUNT 4
#define MIN_DISCOUNT 5
#define MAX_DISCOUNT 20

enum {
    COL_ID, COL_DATE, COL_PATIENT, COL_CONSULT, COL_BED, COL_MEDICINE, COL_LAB,
    COL_TOTAL, COL_INSURANCE, COL_DISCOUNT, COL_PAYABLE, COL_STATUS, COL_WEIGHT, NUM_COLS
};

static GtkWidget *patientCombo, *labEntry, *discountSpin, *reasonCombo;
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

static int read_double(GtkWidget *entry, double *value)
{
    char text[30];
    char extra;
    ui_get_text(entry, text, sizeof(text));
    return sscanf(text, "%lf%c", value, &extra) == 1;
}

static int bill_find(int id)
{
    int i;
    for (i = 0; i < hs.billCount; i++)
        if (hs.bills[i].id == id)
            return i;
    return -1;
}

static int next_bill_id(void)
{
    int i, maxId = 0;
    for (i = 0; i < hs.billCount; i++)
        if (hs.bills[i].id > maxId)
            maxId = hs.bills[i].id;
    return maxId + 1;
}

static const char *patient_name(int id)
{
    int pos = patient_find(id);
    return pos == -1 ? "(removed)" : hs.patients[pos].name;
}

/* [RULE] What the patient pays:
       total - insurance share, then minus the discount (a percentage of what is left). */
static void bill_compute(Bill *b)
{
    double afterInsurance;
    b->total = b->consultationFees + b->bedCharges + b->medicineCharges + b->labCharges;
    afterInsurance = b->total - b->insuranceCovered;
    b->payable = afterInsurance * (1.0 - b->discountPercent / 100.0);
}

/* ---------- Collecting the unbilled items ---------- */

/* [NEW CONCEPT] One function, two jobs, chosen by the "mark" flag:
     mark = 0 -> only ADD UP the charges (for the preview)
     mark = 1 -> add up AND set billed = 1 on every item (when the bill is saved)
   Using the same loops for both guarantees the preview and the saved bill match. */
static void collect_charges(int patientId, Bill *b, int mark)
{
    int i, pos;

    /* [RULE] Consultation: every COMPLETED appointment not billed yet, at the doctor's fee */
    for (i = 0; i < hs.appointmentCount; i++) {
        Appointment *a = &hs.appointments[i];
        if (a->patientId != patientId || a->status != APPT_COMPLETED || a->billed)
            continue;
        pos = doctor_find(a->doctorId);
        if (pos != -1)
            b->consultationFees += hs.doctors[pos].fee;
        if (mark)
            a->billed = 1;
    }

    /* [RULE] Medicines: every medical record not billed yet */
    for (i = 0; i < hs.recordCount; i++) {
        MedicalRecord *r = &hs.records[i];
        if (r->patientId != patientId || r->billed)
            continue;
        b->medicineCharges += record_medicine_total(i);
        if (mark)
            r->billed = 1;
    }

    /* [RULE] Bed charges: only FINISHED stays (discharged). A patient still in a bed is
       billed after discharge, when the number of days is final. */
    for (i = 0; i < hs.admissionCount; i++) {
        Admission *ad = &hs.admission[i];
        if (ad->patientId != patientId || ad->active || ad->billed)
            continue;
        b->bedCharges += admission_cost(i);
        if (mark)
            ad->billed = 1;
    }
}

/* ---------- Receipt text (used by the pop-up AND by the export) ---------- */

/* [NEW CONCEPT] GString: a GLib text that grows by itself, so we can add as many
   lines as we like without worrying about the size of a char array.
   g_string_append_printf works like sprintf but appends. */
static GString *bill_text(const Bill *b, int preview)
{
    GString *s = g_string_new(NULL);
    char date[11];
    int pos = patient_find(b->patientId);

    date_to_string(b->date, date);
    g_string_append_printf(s, "HPMS - Hospital Patient Management System\n");
    g_string_append_printf(s, "Bill no. %d          Date: %s\n", b->id, date);
    g_string_append_printf(s, "Patient: %d - %s\n", b->patientId, patient_name(b->patientId));
    if (pos != -1)
        g_string_append_printf(s, "Insurance: %s\n", INSUARANCE_NAMES[hs.patients[pos].insuarance]);
    g_string_append_printf(s, "----------------------------------------\n");
    g_string_append_printf(s, "Consultation fees   %12.0f RWF\n", b->consultationFees);
    g_string_append_printf(s, "Bed charges         %12.0f RWF\n", b->bedCharges);
    g_string_append_printf(s, "Medicine charges    %12.0f RWF\n", b->medicineCharges);
    g_string_append_printf(s, "Lab charges         %12.0f RWF\n", b->labCharges);
    g_string_append_printf(s, "----------------------------------------\n");
    g_string_append_printf(s, "TOTAL               %12.0f RWF\n", b->total);
    g_string_append_printf(s, "Insurance covers   -%12.0f RWF\n", b->insuranceCovered);
    if (b->discountPercent > 0)
        g_string_append_printf(s, "Discount %.0f%% (%s)\n", b->discountPercent, b->discountReason);
    g_string_append_printf(s, "TO PAY              %12.0f RWF\n", b->payable);
    if (preview)
        g_string_append_printf(s, "Status: not saved yet - choose below\n");
    else
        g_string_append_printf(s, "Status: %s\n", b->paid ? "PAID" : "UNPAID");
    return s;
}

/* Writes the receipt to exports/bill_<id>.txt. Returns 1 if it worked. */
static int bill_export(const Bill *b, char *pathOut, int pathSize)
{
    GString *s;
    FILE *file;

    g_mkdir_with_parents(EXPORT_FOLDER, 0755);
    g_snprintf(pathOut, pathSize, "%s/bill_%d.txt", EXPORT_FOLDER, b->id);
    file = fopen(pathOut, "w");                 /* "w" = write TEXT (not binary) */
    if (file == NULL)
        return 0;
    s = bill_text(b, 0);
    fputs(s->str, file);                        /* s->str is the plain C string inside */
    fclose(file);
    g_string_free(s, TRUE);                     /* TRUE = free the text too */
    return 1;
}

/* ---------- Dropdown and table ---------- */

void billing_refresh_choices(void)
{
    char idText[20], label[100], old[20] = "";
    int i;

    if (gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)) != NULL)
        g_strlcpy(old, gtk_combo_box_get_active_id(GTK_COMBO_BOX(patientCombo)), sizeof(old));

    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(patientCombo));
    for (i = 0; i < hs.patientCount; i++) {
        Patient *p = &hs.patients[i];
        sprintf(idText, "%d", p->id);
        sprintf(label, "%d - %s (%s insurance)", p->id, p->name, INSUARANCE_NAMES[p->insuarance]);
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(patientCombo), idText, label);
    }
    if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(patientCombo), old))
        gtk_combo_box_set_active(GTK_COMBO_BOX(patientCombo), 0);
}

void billing_refresh_table(void)
{
    GtkTreeIter row;
    char date[11], patient[80], c[6][20], discount[40], payable[30];   /* c = 6 texts of 20 chars */
    int i;

    gtk_list_store_clear(store);
    for (i = hs.billCount - 1; i >= 0; i--) {
        Bill *b = &hs.bills[i];

        date_to_string(b->date, date);
        sprintf(patient, "%d - %s", b->patientId, patient_name(b->patientId));
        sprintf(c[0], "%.0f", b->consultationFees);
        sprintf(c[1], "%.0f", b->bedCharges);
        sprintf(c[2], "%.0f", b->medicineCharges);
        sprintf(c[3], "%.0f", b->labCharges);
        sprintf(c[4], "%.0f", b->total);
        sprintf(c[5], "%.0f", b->insuranceCovered);
        if (b->discountPercent > 0)
            sprintf(discount, "%.0f%% %s", b->discountPercent, b->discountReason);
        else
            strcpy(discount, "-");
        sprintf(payable, "%.0f RWF", b->payable);

        gtk_list_store_append(store, &row);
        gtk_list_store_set(store, &row,
                           COL_ID, b->id,
                           COL_DATE, date,
                           COL_PATIENT, patient,
                           COL_CONSULT, c[0],
                           COL_BED, c[1],
                           COL_MEDICINE, c[2],
                           COL_LAB, c[3],
                           COL_TOTAL, c[4],
                           COL_INSURANCE, c[5],
                           COL_DISCOUNT, discount,
                           COL_PAYABLE, payable,
                           COL_STATUS, b->paid ? "Paid" : "Unpaid",
                           /* [RENDER] unpaid bills in bold, like their patients in the Patients tab */
                           COL_WEIGHT, b->paid ? PANGO_WEIGHT_NORMAL : PANGO_WEIGHT_BOLD,
                           -1);
    }
}

static void add_column(GtkWidget *tree, const char *title, int colIndex)
{
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column = gtk_tree_view_column_new_with_attributes(
        title, renderer, "text", colIndex, "weight", COL_WEIGHT, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tree), column);
}

static void refresh_all(void)
{
    billing_refresh_table();
    patients_refresh_table();          /* the patient's row becomes bold / normal */
}

/* ---------- The bill pop-up ---------- */

/* [NEW CONCEPT] A dialog with OUR OWN buttons. gtk_dialog_new_with_buttons takes pairs
   of (button text, response number) ending with NULL. gtk_dialog_run waits and
   returns the number of the button that was clicked.
   [RENDER] The receipt is shown in a monospace font so the amounts line up. */
enum { RESPONSE_UNPAID = 1, RESPONSE_PAID = 2 };

static int show_bill_dialog(GtkWidget *anyWidget, const Bill *b)
{
    GtkWidget *dialog, *content, *label;
    GString *text = bill_text(b, 1);
    char *markup;
    int answer;

    dialog = gtk_dialog_new_with_buttons("Bill preview",
                 GTK_WINDOW(gtk_widget_get_toplevel(anyWidget)), GTK_DIALOG_MODAL,
                 "Cancel", GTK_RESPONSE_CANCEL,
                 "Save as Unpaid", RESPONSE_UNPAID,
                 "Save as Paid", RESPONSE_PAID,
                 NULL);

    /* g_markup_printf_escaped makes the text safe for Pango markup (e.g. a '&' in a name) */
    markup = g_markup_printf_escaped("<tt>%s</tt>", text->str);
    label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(label), markup);
    content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_container_set_border_width(GTK_CONTAINER(content), 12);
    gtk_container_add(GTK_CONTAINER(content), label);
    gtk_widget_show_all(dialog);

    answer = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    g_free(markup);
    g_string_free(text, TRUE);
    return answer;
}

/* ---------- Button actions ---------- */

static void on_generate(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Bill b;
    char message[200];
    int patientPos, answer;

    if (hs.billCount == MAX_BILLS) {
        ui_message(w, GTK_MESSAGE_ERROR, "The bills list is full.");
        return;
    }
    memset(&b, 0, sizeof(b));

    b.patientId = combo_get_id(patientCombo);
    patientPos = patient_find(b.patientId);
    if (patientPos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Choose a patient from the list.");
        return;
    }

    /* [RULE] Lab charges are typed by the cashier: a number, 0 or more (empty = 0) */
    if (gtk_entry_get_text(GTK_ENTRY(labEntry))[0] == '\0')
        b.labCharges = 0;
    else if (!read_double(labEntry, &b.labCharges) || b.labCharges < 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "Lab charges must be a number (0 or more).");
        return;
    }

    collect_charges(b.patientId, &b, 0);           /* 0 = only add up, do not mark yet */

    /* [RULE] No empty bills */
    if (b.consultationFees + b.bedCharges + b.medicineCharges + b.labCharges == 0) {
        ui_message(w, GTK_MESSAGE_ERROR,
                   "This patient has nothing to bill: no completed appointments, "
                   "medical records or finished stays that are not billed yet.");
        return;
    }

    b.id = next_bill_id();
    b.date = date_today();
    b.total = b.consultationFees + b.bedCharges + b.medicineCharges + b.labCharges;
    b.insuranceCovered = b.total * INSURANCE_RATES[hs.patients[patientPos].insuarance];
    bill_compute(&b);

    answer = show_bill_dialog(w, &b);
    if (answer != RESPONSE_PAID && answer != RESPONSE_UNPAID)
        return;                                    /* Cancel or closed: nothing saved */

    /* Now the bill is real: mark the items as billed and save the bill */
    {
        Bill check;
        memset(&check, 0, sizeof(check));
        collect_charges(b.patientId, &check, 1);   /* 1 = mark every item billed = 1 */
    }
    b.paid = (answer == RESPONSE_PAID);
    hs.bills[hs.billCount] = b;
    hs.billCount++;

    sprintf(message, "Bill %d: total %.0f, insurance %.0f, to pay %.0f RWF (%s)",
            b.id, b.total, b.insuranceCovered, b.payable, b.paid ? "Paid" : "Unpaid");
    history_add("Bill", b.patientId, 0, message);

    gtk_entry_set_text(GTK_ENTRY(labEntry), "");
    refresh_all();
}

static void on_mark_paid(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    char message[150];
    int pos = bill_find(selectedId);

    if (pos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Click a bill in the table first.");
        return;
    }
    if (hs.bills[pos].paid) {
        ui_message(w, GTK_MESSAGE_ERROR, "This bill is already paid.");
        return;
    }
    sprintf(message, "Mark bill %d (%.0f RWF) as paid?", hs.bills[pos].id, hs.bills[pos].payable);
    if (!ui_confirm(w, message))
        return;

    hs.bills[pos].paid = 1;
    sprintf(message, "Bill %d paid: %.0f RWF", hs.bills[pos].id, hs.bills[pos].payable);
    history_add("Payment", hs.bills[pos].patientId, 0, message);
    refresh_all();
}

static void on_discount(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Bill *b;
    char message[200];
    int pos = bill_find(selectedId);
    /* [NEW CONCEPT] A spin button holds a number with + and - arrows,
       already limited to MIN_DISCOUNT..MAX_DISCOUNT */
    int percent = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(discountSpin));
    double before;

    if (pos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Click a bill in the table first.");
        return;
    }
    b = &hs.bills[pos];
    /* [RULE] Only an unpaid bill can get a discount, and only once */
    if (b->paid) {
        ui_message(w, GTK_MESSAGE_ERROR, "A paid bill cannot get a discount.");
        return;
    }
    if (b->discountPercent > 0) {
        ui_message(w, GTK_MESSAGE_ERROR, "This bill already has a discount.");
        return;
    }
    /* [RULE] 5% to 20% (the spin button already limits this; checked again for safety) */
    if (percent < MIN_DISCOUNT || percent > MAX_DISCOUNT) {
        ui_message(w, GTK_MESSAGE_ERROR, "Discount must be between 5% and 20%.");
        return;
    }

    sprintf(message, "Give %d%% discount (%s) on bill %d?", percent,
            DISCOUNT_REASONS[gtk_combo_box_get_active(GTK_COMBO_BOX(reasonCombo))], b->id);
    if (!ui_confirm(w, message))
        return;

    before = b->payable;
    b->discountPercent = percent;
    g_strlcpy(b->discountReason, DISCOUNT_REASONS[gtk_combo_box_get_active(GTK_COMBO_BOX(reasonCombo))],
              sizeof(b->discountReason));
    bill_compute(b);

    sprintf(message, "Bill %d: %d%% discount (%s), %.0f -> %.0f RWF",
            b->id, percent, b->discountReason, before, b->payable);
    history_add("Discount", b->patientId, 0, message);
    refresh_all();
    ui_message(w, GTK_MESSAGE_INFO, message);
}

static void on_export(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    char path[100], message[200];
    int pos = bill_find(selectedId);

    if (pos == -1) {
        ui_message(w, GTK_MESSAGE_ERROR, "Click a bill in the table first.");
        return;
    }
    if (!bill_export(&hs.bills[pos], path, sizeof(path))) {
        ui_message(w, GTK_MESSAGE_ERROR, "Could not write the receipt file.");
        return;
    }
    sprintf(message, "Receipt saved to %s", path);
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

GtkWidget *billing_tab_new(void)
{
    GtkWidget *page, *grid, *generateButton, *actions, *paidButton, *discountButton,
              *exportButton, *tree, *scroll;

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);

    patientCombo = gtk_combo_box_text_new();
    gtk_widget_set_size_request(patientCombo, 340, -1);
    labEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(labEntry), "0");
    generateButton = gtk_button_new_with_label("Generate Bill...");

    ui_add_field(grid, "Patient:", patientCombo, 0, 0);
    ui_add_field(grid, "Lab charges (RWF):", labEntry, 0, 2);
    gtk_grid_attach(GTK_GRID(grid), generateButton, 4, 0, 1, 1);
    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 0);
    g_signal_connect(generateButton, "clicked", G_CALLBACK(on_generate), NULL);

    /* Actions on the selected bill */
    actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    paidButton = gtk_button_new_with_label("Mark Selected Paid");
    exportButton = gtk_button_new_with_label("Export Selected Receipt");
    discountButton = gtk_button_new_with_label("Apply Discount");
    discountSpin = gtk_spin_button_new_with_range(MIN_DISCOUNT, MAX_DISCOUNT, 1);
    reasonCombo = ui_combo_new(DISCOUNT_REASONS, DISCOUNT_REASON_COUNT);

    gtk_box_pack_start(GTK_BOX(actions), paidButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(actions), exportButton, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(actions), discountButton, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(actions), reasonCombo, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(actions), gtk_label_new("% for"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(actions), discountSpin, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(actions), gtk_label_new("Discount:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), actions, FALSE, FALSE, 0);

    g_signal_connect(paidButton, "clicked", G_CALLBACK(on_mark_paid), NULL);
    g_signal_connect(discountButton, "clicked", G_CALLBACK(on_discount), NULL);
    g_signal_connect(exportButton, "clicked", G_CALLBACK(on_export), NULL);

    store = gtk_list_store_new(NUM_COLS,
                               G_TYPE_INT,     /* ID */
                               G_TYPE_STRING,  /* Date */
                               G_TYPE_STRING,  /* Patient */
                               G_TYPE_STRING,  /* Consultation */
                               G_TYPE_STRING,  /* Bed */
                               G_TYPE_STRING,  /* Medicine */
                               G_TYPE_STRING,  /* Lab */
                               G_TYPE_STRING,  /* Total */
                               G_TYPE_STRING,  /* Insurance */
                               G_TYPE_STRING,  /* Discount */
                               G_TYPE_STRING,  /* Payable */
                               G_TYPE_STRING,  /* Status */
                               G_TYPE_INT);    /* Weight (hidden) */

    tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    add_column(tree, "ID", COL_ID);
    add_column(tree, "Date", COL_DATE);
    add_column(tree, "Patient", COL_PATIENT);
    add_column(tree, "Consult.", COL_CONSULT);
    add_column(tree, "Bed", COL_BED);
    add_column(tree, "Medicine", COL_MEDICINE);
    add_column(tree, "Lab", COL_LAB);
    add_column(tree, "Total", COL_TOTAL);
    add_column(tree, "Insurance", COL_INSURANCE);
    add_column(tree, "Discount", COL_DISCOUNT);
    add_column(tree, "To pay", COL_PAYABLE);
    add_column(tree, "Status", COL_STATUS);

    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)), "changed",
                     G_CALLBACK(on_row_selected), NULL);

    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), tree);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    billing_refresh_choices();
    billing_refresh_table();
    return page;
}
