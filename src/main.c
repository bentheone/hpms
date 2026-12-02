#include <stdio.h>
#include <gtk/gtk.h>
#include "models.h"
#include "dates.h"
#include "storage.h"
#include "history.h"
#include "patients.h"
#include "doctors.h"
#include "appointments.h"
#include "records.h"
#include "admissions.h"
#include "billing.h"
#include "history_view.h"
#include "reports.h"

/* Runs every time the user switches tab. Each tab redraws its dropdowns and
   table from hs, so whatever changed in another tab is shown straight away. */
static void on_switch_page(GtkNotebook *notebook, GtkWidget *page, guint pageNum, gpointer data)
{
    patients_refresh_table();
    doctors_refresh_table();
    appointments_refresh_choices();
    appointments_refresh_table();
    records_refresh_choices();
    records_refresh_table();
    admissions_refresh_choices();
    admissions_refresh_table();
    billing_refresh_choices();
    billing_refresh_table();
    history_refresh_choices();
    history_refresh_table();
    reports_refresh();
}

static void activate(GtkApplication *app, gpointer user_data)
{
    GtkWidget *window;
    GtkWidget *notebook;

    window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window), "HPMS - Hospital Patient Management System");
    gtk_window_set_default_size(GTK_WINDOW(window), 1150, 680);

    notebook = gtk_notebook_new();

    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), patients_tab_new(),     gtk_label_new("Patients"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), doctors_tab_new(),      gtk_label_new("Doctors"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), appointments_tab_new(), gtk_label_new("Appointments"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), records_tab_new(),      gtk_label_new("Medical Records"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), admissions_tab_new(),   gtk_label_new("Admissions"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), billing_tab_new(),      gtk_label_new("Billing"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), history_tab_new(),      gtk_label_new("History"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), reports_tab_new(),      gtk_label_new("Reports"));

    /* Connected AFTER all pages exist (adding the first page fires "switch-page") */
    g_signal_connect(notebook, "switch-page", G_CALLBACK(on_switch_page), NULL);

    gtk_container_add(GTK_CONTAINER(window), notebook);
    gtk_widget_show_all(window);
}

int main(int argc, char *argv[])
{
    GtkApplication *app;
    int status;

    /* 1. Load everything saved last time (or start empty if there are no files) */
    storage_load_all();

    /* 2. Run the window until the user closes it */
    app = gtk_application_new("rw.benjamin.hpms", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);

    /* 3. The window is closed: save everything */
    storage_save_all();
    return status;
}
