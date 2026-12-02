#include <stdio.h>
#include <string.h>
#include <time.h>
#include "models.h"
#include "dates.h"
#include "history.h"


// Records one operation with the current date and time

void history_add(const char *action, int patientId, int doctorId, const char *details)
{
    HistoryEntry *h;
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    int i;
    // If the list if sull, dropo the oldest entry by moving all others up by one place
    if(hs.historyCount == MAX_HISTORY) {
        for ( i = 1; i < MAX_HISTORY; i++)
            hs.history[i - 1] = hs.history[i];
        hs.historyCount--;
        
    }


    h = &hs.history[hs.historyCount];
    strftime(h->timestamp, sizeof(h->timestamp), "%d-%m-%Y %H:%M:%S", t);
    h->date = date_today();
    strncpy(h->action, action, sizeof(h->action) - 1);
    h->action[sizeof(h->action) - 1] = '\0';
    h->patientId = patientId;
    h->doctorId = doctorId;
    strncpy(h->details, details, sizeof(h->details) - 1);
    h->details[sizeof(h->details) -1] = '\0';

    hs.historyCount++;

}