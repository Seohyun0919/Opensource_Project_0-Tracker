#ifndef FLOW_H
#define FLOW_H

#include "common.h"
#include "timer.h"
#include "ghost.h"


typedef enum { FLOW_STUDY, FLOW_RESULT, FLOW_DONE } FlowState;

typedef struct {
    FlowState state;
    Session rec;
    TimerState timer;
    double last_tick;
    int prev_distract_sec;
    int distracting;      // 1이면 경고 화면
    int warn_keyword;     // 이탈 키워드 번호, 없으면 -1
    int save_ok;   // 저장 성공 1, 실패 0
    int show_detail;
    int total_points; // 학습 종료 후 누적 포인트
    int bonus_points;
    AnalysisResult analysis; // 학습 분석 결과
    GhostResult ghost; // 고스트 모드 결과
} SessionFlow;

void flow_start(SessionFlow* f, const Session* plan);
void flow_resume(SessionFlow* f, const Session* saved);
void flow_update(SessionFlow* f);        // 매 프레임 호출
void flow_draw(const SessionFlow* f);    // BeginDrawing 안에서 호출

void draw_detail_screen(
    const char* subject,
    int goal_min,
    int study_sec,
    int distract_sec,
    int distract_count,
    int earn,
    int penalty,
    int bonus,
    int total_points,
    const AnalysisResult* analysis
);

#endif