/* A second file, whose names can be the same as in harbour.c. */
#include "harbour.h"

const char* Harbour_Names[3] = {"north", "south"};

static int Longer(const Boat* boat, int value) {
    return boat->length + Harbour_Visits > value;
}

int Lighthouse_Judge(const Boat* boat, int value) {
    BoatRule rule = Longer;
    Harbour_Visits++;
    return rule(boat, value) + 40;
}

int Lighthouse_KnowsRule(BoatRule rule) {
    return rule == Lighthouse_Judge ? 1 : rule == Longer ? 2 : rule == Harbour_Rule(0) ? 3 : 0;
}

const char* Lighthouse_FirstName(void) {
    Harbour_Names[2] = "west";
    return *Harbour_Names;
}
