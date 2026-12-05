#include <string.h>
#include <time.h> 
#include <windows.h>

#include "detect.h"
#include "keyword.h"
#include "warning.h"

#define TITLE_SIZE (MAX_TITLE_LEN * 3 + 1)
// 과목명 하나를 담는 배열의 크기
#define SUBJECT_SIZE (MAX_SUBJECT_LEN * 3 + 1)

#define IDLE_LIMIT_SEC (5 * 60)
#define IDLE_RESPONSE_SEC 15
#define DISTRACT_HISTORY_SEC (IDLE_LIMIT_SEC + IDLE_RESPONSE_SEC + 1)

static int idle_warning_requested_at = -1;
static int idle_warning_shown_at = -1;
static int idle_counted_until = -1;
static int idle_extra_sec = 0;
static int previous_keyword_total = 0;
static int counted_second[DISTRACT_HISTORY_SEC];

static int was_distract = 0;
static int candidate_start = -1;
static int last_sec = -1;
static int distract_total = 0;

static int keyword_sec[MAX_KEYWORDS] = {0};
static int candidate_sec[MAX_KEYWORDS] = {0};
static int last_index = -1;
// 허용 키워드 (제목에 있으면 학습 이탈 키워드가 있어도 학습으로 봄)
static char allow_keywords[2][KEYWORD_SIZE] = {"강의", "인강"};
// 현재 공부하는 과목명 (소문자로 바꿔서 저장함)
// 제목에 과목명이 있다면 학습으로 봄 
static char subject_lower[SUBJECT_SIZE] ="";

// 창 기록 저장용
static char read_title[TITLE_SIZE] = ""; // detect_current_window가 방금 읽은 창 제목
static char cur_title[TITLE_SIZE] = ""; // 현재 보고 있는 창 제목
static char cur_switch_time[9] = ""; // 특정 창으로 바뀐 시각
static int cur_start = -1; // 특정 창으로 바뀐 순간의 elapsed임 

// 영문 대문자만 소문자로 바꿈
// 예를 들어 창 제목에 YOUTUBE가 있어도 YouTube 키워드에 걸리게 함
static void make_lower(char text[])
{
    for (int i = 0; text[i] != '\0'; i++)
    {
        if (text[i] >= 'A' && text[i] <= 'Z')
        {
            text[i] += 'a' - 'A';
        }
    }
}

// 문자열의 글자 수를 셈 (한글 1글자는 1)
// UTF-8에서 한글은 3바이트이기 때문에 이어지는 바이트는 계산하지 않음 
static int count_chars(const char text[])
{
    int count = 0;

    for (int i = 0; text[i] != '\0'; i++)
    {
        if (((unsigned char) text[i] & 0xC0) != 0x80)
        {
            count ++;
        }
    }
    return count;
}

// 현재 활성 창을 한 번 검사함
// 키워드에 걸리면 목록에서 몇 번째 칸인지 돌려줌 (첫 번째 칸은 0)
// 걸리는 키워드가 없으면 -1을 돌려줌
// 허용 키워드(강의, 인강)나 과목명이 제목에 있다면 학습으로 보고 -1을 돌려준다 
// 창 제목이 비어 있거나 읽지 못하면 -2를 돌려줌 
int detect_current_window(void)
{
    wchar_t wide_title[MAX_TITLE_LEN + 1];
    char title[TITLE_SIZE];

    // GetForegroundWindow()로 사용자가 현재 보고 있는 활성 창을 가져옴
    HWND window = GetForegroundWindow();

    // 창이 없거나 제목을 읽지 못하면 비교할 수 없으므로 여기서 끝냄
    // -1(학습) 대신 -2를 돌려줌 
    // 바탕화면, 작업 표시줄처럼 제목이 비어있는 창을 학습으로 인식하지 않고 바로 이전 상태로 이어가기 위함  
    if (window == NULL || GetWindowTextW(window, wide_title, MAX_TITLE_LEN + 1) == 0)
    {
        read_title[0] = '\0';
        return -2;
    }

    // Windows에서 읽어 온 제목을 키워드와 같은 UTF-8 문자열로 바꿈
    if (WideCharToMultiByte(CP_UTF8, 0, wide_title, -1,
                            title, sizeof(title), NULL, NULL) == 0)
    {
        return -1;
    }

    // 경고창과 고스트 팝업창은 이전 상태 유지 
    if (strcmp(title, "0:Tracker WARNING") == 0 || strcmp(title, "0:Tracker GHOST") == 0)
    {
        return -2;
    }

    // 소문자로 바꾸기 전의 원래 제목을 기억함 
    // 창 기록에 저장할 제목임 
    strcpy(read_title, title);

    make_lower(title);

    // 허용 키워드(강의, 인강)가 제목에 있다면 학습으로 봄
    // ex. "C언어 강의 - YouTube" -> YouTube가 있어도 학습으로 봄 
    for (int i = 0; i < 2; i++)
    {
        if (strstr(title, allow_keywords[i]) != NULL)
        {
            return -1;
        }
    }

    // 과목명이 제목에 있다면 학습으로 봄 
    // ex. 과목이 오픈소스라면 "오픈소스의 역사 - YouTube" -> 학습으로 봄 
    // 과목명이 1글자면 (ex. "C") 거의 대다수의 제목에 걸리기 때문에 2글자 이상일 때만 검사함 
    if (count_chars(subject_lower) >= 2 && strstr(title, subject_lower) != NULL)
    {
        return -1;
    } 

    // 목록 앞에서부터 창 제목에 들어 있는 키워드를 찾음
    for (int i = 0; i < keyword_count(); i++)
    {
        char keyword[KEYWORD_SIZE];

        // 저장된 키워드 표기는 그대로 두고 비교용 복사본만 소문자로 바꿈
        strcpy(keyword, keyword_at(i));
        make_lower(keyword);

        // strstr()은 제목에 키워드가 들어 있으면 그 위치를 돌려줌
        // 여러 키워드가 들어 있으면 목록에서 먼저 찾은 칸을 돌려줌
        if (strstr(title, keyword) != NULL)
        {
            return i;
        }
    }

    return -1;
}

// 현재 보고 있던 창의 기록을 window_log.txt에 한 줄 저장함
// 창이 바뀌거나 학습이 끝날 때 부름 
static void save_current_window(Session* rec, int elapsed)
{
    WindowLog log;

    // 아직 기억한 창이 없다면 저장할 것은 없음 
    if (cur_start < 0)
    {
        return;
    }

    strcpy(log.switch_time, cur_switch_time);
    strcpy(log.window_title, cur_title);
    log.stay_sec = elapsed - cur_start;

    // 창이 바뀌는 순간 판정 그대로 사용함
    // 이탈로 판정된 창이면 1임
    // 5초 유예 안에 돌아와서 이탈로 세지 않은 창이면 0임
    log.is_distract = was_distract;

    // 0초 머문 창은 저장하지 않음 
    if (log.stay_sec > 0)
    {
        saveWindowLog(rec->session_num, &log);
    }
}

// 방금 창을 현재 보고 있는 창으로 기억함 
static void remember_window(int elapsed)
{
    time_t now = time(NULL);
    struct tm t;

    // 현재 시각을 HH:MM:SS 형식으로 저장함 
    localtime_s(&t, &now);
    strftime(cur_switch_time, sizeof(cur_switch_time), "%H:%M:%S", &t);

    strcpy(cur_title, read_title);
    cur_start = elapsed;
}

void init_detect(void)
{
    was_distract = 0;
    candidate_start = -1;
    last_sec = -1;
    distract_total = 0;

    last_index = -1;

    idle_warning_requested_at = -1;
    idle_warning_shown_at = -1;
    idle_counted_until = -1;
    idle_extra_sec = 0;
    previous_keyword_total = 0; 

    for (int i = 0; i < DISTRACT_HISTORY_SEC; i++)
    { 
        counted_second[i] = -1;
    }

    // 창 기록 상태도 처음으로 바꿈 
    read_title[0] = '\0';
    cur_title[0] = '\0';
    cur_switch_time[0] = '\0';
    cur_start = -1;

    for (int i = 0; i < MAX_KEYWORDS; i++)
    {
        keyword_sec[i] = 0;
        candidate_sec[i] = 0;
    }
}

static void update_idle_detect(Session* rec, int elapsed)
{
    // 기존 키워드 감지가 이번 검사에서 새로 집계한 초를 표시한다.
    int keyword_total = rec->distract_sec;
    int keyword_delta = keyword_total - previous_keyword_total;
    previous_keyword_total = keyword_total;

    for (int sec = elapsed - keyword_delta; sec < elapsed; sec++)
    {
        int slot = sec % DISTRACT_HISTORY_SEC;

        if (counted_second[slot] == sec)
        {
            // 무입력으로 먼저 집계했던 초가 키워드 이탈로도 확정됐다.
            idle_extra_sec--;
        }

        counted_second[slot] = sec;
    }

    int visible = is_warning_visible();

    if (!visible)
    {
        if (idle_warning_shown_at >= 0)
        {
            idle_warning_requested_at = -1;
            idle_warning_shown_at = -1;
            idle_counted_until = -1;
        }

        LASTINPUTINFO input = {0};
        input.cbSize = sizeof(input);

        if (elapsed >= IDLE_LIMIT_SEC &&
            (idle_warning_requested_at < 0 ||
             elapsed - idle_warning_requested_at >= IDLE_RESPONSE_SEC) &&
            GetLastInputInfo(&input) &&
            GetTickCount() - input.dwTime >= IDLE_LIMIT_SEC * 1000UL)
        {
            warning();
            idle_warning_requested_at = elapsed;
        }
    }
    else if (idle_warning_requested_at >= 0)
    {
        if (idle_warning_shown_at < 0)
        {
            idle_warning_shown_at = elapsed;
        }

        if (elapsed - idle_warning_shown_at >= IDLE_RESPONSE_SEC)
        {
            if (idle_counted_until < 0)
            {
                idle_counted_until = idle_warning_shown_at - IDLE_LIMIT_SEC;

                // 키워드 이탈이 이미 진행 중이면 횟수를 중복해서 올리지 않는다.
                if (!was_distract)
                {
                    rec->distract_count++;
                }
            }

            for (int sec = idle_counted_until; sec < elapsed; sec++)
            {
                int slot = sec % DISTRACT_HISTORY_SEC;

                if (counted_second[slot] != sec)
                {
                    counted_second[slot] = sec;
                    idle_extra_sec++;
                }
            }

            idle_counted_until = elapsed;
        }
    }

    rec->distract_sec += idle_extra_sec;
}

void update_detect(Session* rec, int elapsed)
{
    int index;

    // 1초에 한 번만 검사
    if (last_sec == elapsed)
        return;

    // 직전 키워드의 체류 시간 누적
    if (last_sec >= 0 && last_index >= 0)
    {
        int diff = elapsed - last_sec;

        if (was_distract)
            keyword_sec[last_index] += diff;
        else
            candidate_sec[last_index] += diff;
    }

    last_sec = elapsed;

    // 과목명을 소문자로 바꿔서 저장함 (제목과 비교를 위해)
    strcpy (subject_lower, rec -> subject);
    make_lower(subject_lower);
    
    index = detect_current_window();

    // 창이 바뀌었다면 직전 창을 저장하고 새 창을 기억함
    if (cur_start < 0 || strcmp(read_title, cur_title) != 0)
    {
        save_current_window(rec, elapsed);
        remember_window(elapsed);
    }

    // 이탈 키워드 감지
    if (index >= 0)
    {
        if (candidate_start == -1)
            candidate_start = elapsed;

        // 5초 이상 지속되면 이탈로 판단
        if (was_distract == 0 &&
            elapsed - candidate_start >= DISTRACT_GRACE_SEC)
        {
            rec->distract_count++;
            was_distract = 1;

            // 유예 기간의 키워드별 시간도 포함
            for (int i = 0; i < MAX_KEYWORDS; i++)
            {
                keyword_sec[i] += candidate_sec[i];
                candidate_sec[i] = 0;
            }

            warning();
        }

        last_index = index;
    }

    // 정상 학습 복귀
    else if (index == -1)
    {
        if (was_distract == 1)
        {
            distract_total += elapsed - candidate_start;
        }

        was_distract = 0;
        candidate_start = -1;
        last_index = -1;

        // 확정되지 않은 후보 시간 제거
        for (int i = 0; i < MAX_KEYWORDS; i++)
            candidate_sec[i] = 0;
    }

    // 누적 이탈 시간 계산
    rec->distract_sec = distract_total;

    if (was_distract == 1)
    {
        rec->distract_sec += elapsed - candidate_start;
    }

    update_idle_detect(rec, elapsed);
}

// 해당 키워드의 누적 이탈 시간 반환
int get_keyword_sec(int index)
{
    if (index < 0 || index >= keyword_count())
        return 0;

    return keyword_sec[index];
}

// 학습이 끝날 때 한 번 부름
// 마지막 창은 다음 창으로 바뀌지 않기 때문에 여기서 저장함 
void finish_detect(Session* rec, int elapsed)
{
    save_current_window(rec, elapsed);
    cur_start = -1;
}