/*
 * reports.c - Phase 8: the Reports tab. Builds a summary of the whole hospital
 * (patients, doctors, appointments, wards, money) and can export it to a text file.
 *
 * Review tags: [NEW CONCEPT]  [RULE]  [RENDER]
 */
#include <stdio.h>
#include <string.h>
#include "models.h"
#include "dates.h"
#include "ui.h"
#include "records.h"
#include "reports.h"

#define EXPORT_FOLDER "exports"
#define SPECIALISATION_COUNT 5

static GtkWidget *textView;

/* Builds the whole report as one growing text (GString, see billing.c) */
static GString *build_report(void)
{
    GString *s = g_string_new(NULL);
    char today[11];
    int i, w, count[5];
    int admittedNow = 0, withAllergies = 0, bedsUsed;
    double billed = 0, insurance = 0, collected = 0, outstanding = 0, discounts = 0;
    int unpaidBills = 0;

    date_to_string(date_today(), today);
    g_string_append_printf(s, "HPMS - HOSPITAL REPORT\nDate: %s\n", today);
    g_string_append_printf(s, "==================================================\n\n");

    /* --- Patients --- */
    memset(count, 0, sizeof(count));
    for (i = 0; i < hs.patientCount; i++) {
        count[hs.patients[i].status]++;
        if (hs.patients[i].allergies[0] != '\0')
            withAllergies++;
    }
    admittedNow = count[STATUS_ADMITTED];
    g_string_append_printf(s, "PATIENTS\n");
    g_string_append_printf(s, "  Registered ............ %d\n", hs.patientCount);
    g_string_append_printf(s, "  Outpatients ........... %d\n", count[STATUS_OUTPATIENT]);
    g_string_append_printf(s, "  Admitted now .......... %d\n", admittedNow);
    g_string_append_printf(s, "  Discharged ............ %d\n", count[STATUS_DISCHARGED]);
    g_string_append_printf(s, "  With allergies ........ %d\n\n", withAllergies);

    /* --- Doctors by specialisation --- */
    /* [NEW CONCEPT] Counting into an array: the specialisation code is used
       as the index, so count[2] ends up holding the number of surgeons. */
    memset(count, 0, sizeof(count));
    for (i = 0; i < hs.doctorCount; i++)
        count[hs.doctors[i].specialisation]++;
    g_string_append_printf(s, "DOCTORS (%d)\n", hs.doctorCount);
    for (i = 0; i < SPECIALISATION_COUNT; i++)
        g_string_append_printf(s, "  %-22s %d\n", SPECIALIZATION_NAMES[i], count[i]);
    g_string_append_printf(s, "\n");

    /* --- Appointments by status --- */
    memset(count, 0, sizeof(count));
    for (i = 0; i < hs.appointmentCount; i++)
        count[hs.appointments[i].status]++;
    g_string_append_printf(s, "APPOINTMENTS (%d)\n", hs.appointmentCount);
    for (i = 0; i < 3; i++)
        g_string_append_printf(s, "  %-22s %d\n", APPT_STATUS_NAMES[i], count[i]);
    g_string_append_printf(s, "  Medical visits recorded  %d\n\n", hs.recordCount);

    /* --- Wards --- */
    g_string_append_printf(s, "WARD OCCUPANCY\n");
    for (w = 0; w < WARD_COUNT; w++) {
        bedsUsed = 0;
        for (i = 0; i < hs.admissionCount; i++)
            if (hs.admission[i].active && hs.admission[i].ward == w)
                bedsUsed++;
        /* [RENDER] %3.0f%% prints a percentage; "%%" is how printf writes one '%' sign */
        g_string_append_printf(s, "  %-12s %2d / %2d beds  (%3.0f%%)\n", WARD_NAMES[w],
                               bedsUsed, WARD_BEDS[w], 100.0 * bedsUsed / WARD_BEDS[w]);
    }
    g_string_append_printf(s, "\n");

    /* --- Money --- */
    for (i = 0; i < hs.billCount; i++) {
        Bill *b = &hs.bills[i];
        double beforeDiscount = b->total - b->insuranceCovered;
        billed += b->total;
        insurance += b->insuranceCovered;
        discounts += beforeDiscount - b->payable;
        if (b->paid)
            collected += b->payable;
        else {
            outstanding += b->payable;
            unpaidBills++;
        }
    }
    g_string_append_printf(s, "FINANCE (%d bills)\n", hs.billCount);
    g_string_append_printf(s, "  Total billed .......... %12.0f RWF\n", billed);
    g_string_append_printf(s, "  Covered by insurance .. %12.0f RWF\n", insurance);
    g_string_append_printf(s, "  Discounts given ....... %12.0f RWF\n", discounts);
    g_string_append_printf(s, "  Collected (paid) ...... %12.0f RWF\n", collected);
    g_string_append_printf(s, "  Outstanding (%d unpaid) %12.0f RWF\n", unpaidBills, outstanding);

    return s;
}

/* [NEW CONCEPT] A GtkTextView is a multi-line text area. Its text lives in a
   GtkTextBuffer; we replace the whole buffer each time we refresh. */
void reports_refresh(void)
{
    GString *s = build_report();
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(textView));
    gtk_text_buffer_set_text(buffer, s->str, -1);     /* -1 = the text ends at '\0' */
    g_string_free(s, TRUE);
}

static void on_refresh(GtkButton *button, gpointer data)
{
    reports_refresh();
}

static void on_export(GtkButton *button, gpointer data)
{
    GtkWidget *w = GTK_WIDGET(button);
    GString *s;
    FILE *file;
    char path[100], today[11], message[150];
    Date d = date_today();

    /* [RULE] One report file per day: exports/report_dd-mm-yyyy.txt (same day = replaced) */
    sprintf(today, "%02d-%02d-%04d", d.day, d.month, d.year);
    g_mkdir_with_parents(EXPORT_FOLDER, 0755);
    g_snprintf(path, sizeof(path), "%s/report_%s.txt", EXPORT_FOLDER, today);

    file = fopen(path, "w");
    if (file == NULL) {
        ui_message(w, GTK_MESSAGE_ERROR, "Could not write the report file.");
        return;
    }
    s = build_report();
    fputs(s->str, file);
    fclose(file);
    g_string_free(s, TRUE);

    reports_refresh();
    sprintf(message, "Report saved to %s", path);
    ui_message(w, GTK_MESSAGE_INFO, message);
}

GtkWidget *reports_tab_new(void)
{
    GtkWidget *page, *buttons, *refreshButton, *exportButton, *scroll;

    page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(page), 10);

    buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    refreshButton = gtk_button_new_with_label("Refresh Report");
    exportButton = gtk_button_new_with_label("Export Report to File");
    gtk_box_pack_start(GTK_BOX(buttons), refreshButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), exportButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), buttons, FALSE, FALSE, 0);

    g_signal_connect(refreshButton, "clicked", G_CALLBACK(on_refresh), NULL);
    g_signal_connect(exportButton, "clicked", G_CALLBACK(on_export), NULL);

    textView = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(textView), FALSE);        /* read-only */
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(textView), FALSE);
    /* [RENDER] Monospace font so the dotted columns line up */
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(textView), TRUE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(textView), 12);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(textView), 12);

    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), textView);
    gtk_box_pack_start(GTK_BOX(page), scroll, TRUE, TRUE, 0);

    reports_refresh();
    return page;
}
