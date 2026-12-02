#include <stdio.h>
#include <time.h>
#include "dates.h"

// Turns text in form of "05-11-2026" into a Date. Returns 1 if it is a real date



int date_parse(const char *text, Date *d)
{
    char extra;
    if (sscanf(text, "%d-%d-%d%c", &d->day, &d->month, &d->year, &extra) != 3)
        return 0;
    return date_is_valid(*d);
}

// Checks the months is 1-12 and the day exists  in that month (leap years included)

int date_is_valid(Date d)
{
    int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (d.year < 1900 || d.year > 2100) return 0;
    if (d.month < 1 || d.month > 12) return 0;

    // Leap year

    if( (d.year % 4 == 0 && d.year % 100 != 0) || d.year % 400 == 0)
        daysInMonth[1] = 29;
    if (d.day < 1 || d.day > daysInMonth[d.month - 1]) return 0;
    return 1;

}
/* Writes the date as "dd-mm-yyyy", e.g. 5/11/2026 becomes "05-11-2026" */
void date_to_string(Date d, char *out)
{
    sprintf(out, "%02d-%02d-%04d", d.day, d.month, d.year);
}

/* Today's date from the computer's clock */
Date date_today(void)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    Date d;
    d.day = t->tm_mday;
    d.month = t->tm_mon + 1;        
    d.year = t->tm_year + 1900;     
    return d;
}

// Compares year first, then month, then day

int date_compare(Date a, Date b)
{
    if(a.year != b.year) return (a.year < b.year) ? -1 : 1;
    if(a.month != b.month) return (a.month < b.month) ? -1 : 1;
    if(a.day != b.day) return (a.day < b.day) ? -1 : 1;
    return 0;

}


// Turn a date into one number:  the count of days since a fixed starting point. 

static long date_to_day_number(Date d)
{
    long y = d.year;
    long m = d.month;

    if(m<3) {
        y = y -1;
        m = m + 12;
    }

    return 365 * y + y / 4 - y / 100 + y / 400
         + (153 * (m - 3) + 2) / 5
         + d.day;
}

// Days between two dates in numbers

int date_days_between(Date from, Date to)
{
    return (int)(date_to_day_number(to) - date_to_day_number(from));
}


// Day of the week with monday = 0... Sunday = 6 to math doctor.availabledays

int date_weekday(Date d)
{
    return (int)((date_to_day_number(d) + 1) % 7);
}

int date_age(Date dob)
{
    Date today = date_today();
    int age = today.year - dob.year;
    if(today.month < dob.month || (today.month && today.day < dob.day))
        age--;
    return age;
}