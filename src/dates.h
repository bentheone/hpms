#ifndef DATES_H
#define DATES_H

#include "models.h"

int date_parse(const char *test, Date *d);
int date_is_valid(Date d);
void date_to_string(Date d, char *out);
Date date_today(void);
int date_compare(Date a, Date b);
int date_days_between(Date from, Date to);
int date_weekday(Date d);
int date_age(Date dob);


#endif