#include "rwanda.h"

const char *DISTRICTS[DISTRICT_COUNT] = {"Gasabo", "Kicukiro", "Nyarugenge"};

const char *SECTORS[DISTRICT_COUNT][MAX_SECTORS] = {
    /* Gasabo (15) */
    { "Bumbogo", "Gatsata", "Gikomero", "Gisozi", "Jabana", "Jali", "Kacyiru", "Kimihurura",
      "Kimironko", "Kinyinya", "Ndera", "Nduba", "Remera", "Rusororo", "Rutunga" },
    /* Kicukiro (10) */
    { "Gahanga", "Gatenga", "Gikondo", "Kagarama", "Kanombe", "Kicukiro", "Kigarama",
      "Masaka", "Niboye", "Nyarugunga" },
    /* Nyarugenge (10) */
    { "Gitega", "Kanyinya", "Kigali", "Kimisagara", "Mageragere", "Muhima", "Nyakabanda",
      "Nyamirambo", "Nyarugenge", "Rwezamenyo" }
};

const int SECTOR_COUNTS[DISTRICT_COUNT] = {15, 10, 10};

