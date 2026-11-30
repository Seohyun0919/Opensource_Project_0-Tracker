
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "common.h"
#include "point.h"

int point(int study_sec, int distract_sec, int bonus_points)
{
    int study_points = earn(study_sec);
    int distract_points = penalty(distract_sec);
    int total_points = loadPoints();

    if (total_points < 0)
        return -1;

    total_points += study_points - distract_points + bonus_points;

    if (total_points < 0)
        total_points = 0;

    FILE* fp = fopen(FILE_POINTS, "w");

    if (fp == NULL) {
        printf("파일 열기 실패\n");
        return -1;
    }

    if (fprintf(fp, "%d\n", total_points) < 0) {
        printf("포인트 저장 실패 1\n");
        fclose(fp);
        return -1;
    }

    if (fclose(fp) != 0) {
        printf("포인트 저장 실패 2\n");
        return -1;
    }

    return total_points;
}

// 학습 포인트
int earn(int study_sec)
{
    return study_sec / 60 * 10;
}

// 이탈 감점 포인트
int penalty(int distract_sec)
{
    return distract_sec / 60 * 10;
}

// 누적 포인트 불러오기
int loadPoints(void)
{
    FILE* fp = fopen(FILE_POINTS, "r");

    if (fp == NULL)
        return 0;

    int total_points;

    if (fscanf(fp, "%d", &total_points) != 1) {
        fclose(fp);
        printf("포인트 불러오기 실패\n");
        return -1;
    }

    fclose(fp);
    return total_points;
}

// 보너스 포인트 계산
int bonus(const Session* rec)
{
    int bonus_points = 0;
    int yesterday_sec = 0;
    int today_sec = 0;
    int has_yesterday = 0;

    // 1. 목표 달성 보너스
    if (rec->goal_min >= 30 &&
        rec->study_sec >= rec->goal_min * 60)
        bonus_points += 200;

    // 2. 전날 날짜 구하기
    int y, m, d;
    
    if (sscanf(rec->date, "%d-%d-%d", &y, &m, &d) != 3)
        return bonus_points;

    struct tm day = {0};

    day.tm_year = y - 1900;
    day.tm_mon = m - 1;
    day.tm_mday = d - 1;
    day.tm_isdst = -1;

    if (mktime(&day) == (time_t)-1)
        return bonus_points;

    char yesterday[11];

    strftime(yesterday, sizeof(yesterday), "%Y-%m-%d", &day);

    // 3. 기존 학습 기록 불러오기
    int count = loadSessions(NULL, 0);

    if (count <= 0)
        return bonus_points;

    Session* list = malloc(sizeof(Session) * count);

    if (list == NULL)
        return bonus_points;

    int n = loadSessions(list, count);

    if (n > count)
        n = count;

    // 4. 같은 사용자, 같은 과목의 학습 시간 합산
    for (int i = 0; i < n; i++) {

        if (strcmp(list[i].user_name, rec->user_name) != 0)
            continue;

        if (strcmp(list[i].subject, rec->subject) != 0)
            continue;

        // 전날 학습 시간 합산
        if (strcmp(list[i].date, yesterday) == 0) {
            yesterday_sec += list[i].study_sec;
            has_yesterday = 1;
        }

        // 오늘 이전 학습 시간 합산
        else if (strcmp(list[i].date, rec->date) == 0) {
            today_sec += list[i].study_sec;
        }
    }

    free(list);

    // 5. 전날 기록 최초 갱신 시 보너스 지급
    if (has_yesterday &&
        today_sec <= yesterday_sec &&
        today_sec + rec->study_sec > yesterday_sec)
        bonus_points += 100;

    return bonus_points;
}
