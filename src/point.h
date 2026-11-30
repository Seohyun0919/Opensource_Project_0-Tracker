
#ifndef POINT_H
#define POINT_H

#include "common.h"

int point(int study_sec, int distract_sec, int bonus_points);
int earn(int study_sec);
int penalty(int distract_sec);
int loadPoints(void);
int bonus(const Session* rec);

#endif
