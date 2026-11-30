#include <stdio.h>
#include <stdlib.h> //atoi를 사용하기 위해서 
#include <string.h> 
#include <windows.h>
#include "ghost.h"

#define GHOST_CHEER_TEXT "최고 기록 때는 학습 이탈 중이었는데, 지금은 집중하고 있어요! 화이팅!"
#define GHOST_PUSH_TEXT "최고 기록 때는 이 시간에 학습하고 있었어요. 다시 학습하러 가세요!"

// 고스트 상태 
static Session ghost_best; // 최고 기록 
static int ghost_timeline[GHOST_MAX_MIN]; // 최고 기록의 1분 타임라인
static int ghost_min = 0; // 최고 기록이 몇 분인지 
static int has_ghost = 0; // 최고 기록이 있으면 1
static int last_text = 0; // 마지막으로 띄운 메시지 (0= 없음, 1= 격려, 2= 자극)
static int last_sec = -1; // 마지막으로 검사한 시각 
static int last_distract_sec = 0; // 1초 전의 누적 이탈 시간 

int build_timeline(const WindowLog list[], int count, int timeline[], int max_min)
{
    int sec = 0;
    int minute;
    int used_min = 0;
    int i;
    int s;

    for (i = 0; i < max_min; i++)
    {
        timeline[i] = 0;
    }

    for (i = 0; i < count; i++)
    {
        for (s = 0; s < list[i].stay_sec; s++)
        {
            minute = sec / 60;

            if (minute >= max_min)
            {
                break;
            }

            if (list[i].is_distract == 1)
            {
                timeline[minute]++;
            }

            sec++;
        }
    }

    used_min = (sec + 59) / 60;
    if (used_min > max_min)
    {
        used_min = max_min;
    }

    for (i = 0; i < used_min; i++)
    {
        if (timeline[i] >= GHOST_DISTRACT_SEC)
        {
            timeline[i] = 0;
        }

        else 
        {
            timeline[i] = 1;
        }
    }
    
    return used_min;
}

// window_log.txt에서 한 줄을 읽을 때 사용하는 버퍼 크기
// 창 제목만 최대 700바이트가 넘기 때문에 넉넉이 1024바이트로 함
#define GHOST_LINE_SIZE 1024

// record.c의 saveWindowLog가 저장한 형식 : 세션번호 \t 전환시간 \t 창제목 \t 머문초 \t 이탈여부
int loadWindowLogs (int session_num, WindowLog* list, int max)
{
    FILE* fp;
    char line[GHOST_LINE_SIZE]; // 파일에서 읽어온 한 줄 
    char* field[5]; // 한 줄을 탭으로 나눈 5칸의 시작 위치 
    int n; // 지금까지 나눈 칸 수
    int count =0; // 불러온 창 기록 개수 
    int i;

    // 창 기록 파일을 열어줌
    // 한 번도 저장을 안 했다면 파일이 없음 -> 기록 0개 
    if (fopen_s(&fp, FILE_WINDOW_LOG, "r") != 0)
    {
        return 0;
    }

    // 한 줄씩 읽음 (list가 꽉 참 or 파일이 끝남 -> 멈춤)
    while(count < max && fgets(line, sizeof(line), fp) != NULL)
    {
        // 줄 끝의 줄바꿈 문자 지움 
        line[strcspn(line, "\r\n")] = '\0';

        // 탭 기준으로 5칸으로 나눔 
        // ex. "1\t10:00:00\t유튜브\t60\t1" -> "1" / "10:00:00" / "유튜브" / "60" / "1"
        field[0] = line; // 첫 칸은 줄의 맨 앞에부터 
        n = 1;
        for(i = 0; line[i] != '\0' && n < 5; i++)
        {
            if (line[i] == '\t')
            {
                line[i] = '\0'; // 탭 자리에서 문자열 끊음 
                field[n] = &line[i+1]; // 다음 칸은 탭 바로 뒤
                n++;
            }
        }

        // 칸수가 5개가 아닌 줄은 건너뜀 
        if (n!=5) continue;

        // 찾는 세션 번호가 아니어도 건너뜀 
        if (atoi(field[0]) != session_num) continue;

        // 나눈 칸을 WindowLog에 채움
        // _TRUNCATE : 칸보다 길다면 넘치지 않도록 잘라서 채워 넣음 
        strncpy_s(list[count].switch_time, sizeof(list[count].switch_time), field[1], _TRUNCATE);
        strncpy_s(list[count].window_title, sizeof(list[count].window_title), field[2], _TRUNCATE);
       
        list[count].stay_sec = atoi(field[3]); // 글자 60 -> 숫자 60
        
        list[count].is_distract = atoi(field[4]); // 글자 1 -> 숫자 1
        
        count++;
    }

    fclose(fp);
    return count;
}

int makeTimeline(int session_num, int* timeline, int max_min)
{
    static WindowLog list[2000];
    int count;

    count = loadWindowLogs(session_num, list, 2000);
    
    return build_timeline(list, count, timeline, max_min);
}

int load_ghost(const char* subject, Session* best, int best_timeline[], int* best_min)
{
    *best_min = 0;

    if (findBestSession(subject, best) == 0)
    {
        printf("[고스트] '%s' 과목은 최고 기록 없습니다. 비교 없이 진행합니다.\n", subject);
        return 0;
    }

    *best_min = makeTimeline(best->session_num, best_timeline, GHOST_MAX_MIN);

    printf("[고스트] '%s' 최고 기록을 불러왔습니다. (%d분)\n", subject, *best_min);
    return 1;
}

// 같은 과목의 최고 기록을 가져오고 상태를 처음으로 되돌림
int init_ghost(const char* subject)
{
    has_ghost = load_ghost(subject, &ghost_best, ghost_timeline, &ghost_min);
    last_text = 0;
    last_sec = -1;
    last_distract_sec = 0;

    return has_ghost;
}

// 1초마다 부름
// 같은 시간대(몇 분)의 최고 기록과 현재를 비교하여 상태가 바뀔때만 메시지를 줌 (메시지 띄울 게 없다면 NULL)
const char* update_ghost(const Session* rec, int elapsed)
{
    int minute;
    int now_distract;
    int text = 0;

    // 최고 기록이 없다면 비교 X
    if (has_ghost == 0)
    {
        return NULL;
    }

    // 1초에 한 번씩만 검사 
    if (last_sec == elapsed)
    {
        return NULL;
    }
    last_sec = elapsed;

    // 누적 이탈 시간이 1초 전보다 늘었다면 현재 학습 이탈 중 
    now_distract = (rec -> distract_sec > last_distract_sec);
    last_distract_sec = rec -> distract_sec;

    // 현재 몇 분째인지 (0부터)
    minute = elapsed / 60;

    // 최고 기록보다 오래 학습하는 중이라면 비교할 칸이 없음 
    if (minute >= ghost_min)
    {
        return NULL;
    }

    if (ghost_timeline[minute] == 0 && now_distract == 0)
    {
        text = 1; // 최고 기록 때는 학습 이탈 중이었으나 현재는 학습중 -> 격려 메세지 출력 
    }

    else if (ghost_timeline[minute] == 1 && now_distract == 1)
    {
        text = 2; // 최고 기록 때는 학습 중이었으나 현재는 학습 이탈중 -> 자극 메세지 출력 
    }

    // 상태가 바뀌지 않았다면 메세지를 출력하지 않음
    if (text == last_text)
    {
        return NULL;
    }
    last_text = text;

    if (text == 1)
    {
        return GHOST_CHEER_TEXT;
    }

    else if (text == 2)
    {
        return GHOST_PUSH_TEXT;
    }

    return NULL;   
}

GhostResult finish_ghost(const Session* today)
{
    GhostResult result;

    result.has_best = has_ghost;
    result.today_sec = today->study_sec;
    result.best_sec = 0;
    result.is_new = 0;

    if (has_ghost == 1)
    {
        result.best_sec = ghost_best.study_sec;
    }

    // 오늘 학습 기록이 더 길다면 갱신 (짧거나 같다면 그대로 두기)
    // 최고 기록은 세션 기록 중 가장 긴 것을 찾아서 사용함
    // 오늘 세션이 저장되면 다음부터 자동으로 새 최고 기록으로 바뀜 
    if (today->study_sec > result.best_sec)
    {
        result.is_new = 1;
    }

    return result;
}

// 팝업 스레드가 실행하는 함수
// 확인을 누를 때까지 이 스레드만 멈추고, 타이머와 학습 이탈 감지는 계속 돌아감 
static DWORD WINAPI ghost_popup_thread(LPVOID param)
{
    wchar_t* wide_text = (wchar_t*)param;

    MessageBoxW(NULL, wide_text, L"0:Tracker GHOST", MB_OK | MB_ICONINFORMATION | MB_TOPMOST);

    // show_ghost_popup에서 malloc으로 받은 메모리를 다 사용한 후 돌려줌
    free(wide_text);
    return 0;
}

// 고스트 메세지를 팝업 창으로 띄움
// 팝업을 별도의 스레드에서 띄움 -> 호출한 쪽 GUI는 멈추지 않음 
void show_ghost_popup(const char* text)
{
    wchar_t* wide_text; // 팝업에 넣을 윈도우용 문자열
    HANDLE thread; // 새로 만든 스레드의 번호표 

    // 지역 배열은 이 함수가 끝나면 사라지는데, 팝업 스레드는 그 뒤에 문자열을 사용
    // -> malloc으로 받아서 스레드가 다 쓰고 그리고 나서 free 
    wide_text = (wchar_t*)malloc(256 * sizeof(wchar_t));
    if(wide_text == NULL)
    {
        return;
    }

    // UTF-8 메세지를 MessageBoxW가 읽을 수 있는 윈도우용 문자열로 바꿈
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide_text, 256);

    // 새 스레드를 만들어서 ghost_popup_thread(wide_text)를 실행
    thread = CreateThread(NULL, 0, ghost_popup_thread, wide_text, 0, NULL);
    if (thread == NULL)
    {
        free(wide_text); // 스레드를 못 만들면 여기서 메모리 돌려줌 
        return;
    }

    // 스레드가 끝날 때까지 기다리지 않기 때문에 번호표 바로 닫음 
    CloseHandle(thread);
}


#ifdef GHOST_TEST

void print_time(int total_sec)
{
    int hour = total_sec / 3600;
    int min = (total_sec % 3600) / 60;
    int sec = total_sec % 60;

    if (hour > 0)
    {
        printf("%d시간 %d분 %d초", hour, min, sec);
    }

    else if (min > 0)
    {
      printf("%d분 %d초", min, sec);
    }   
    
    else
    {
        printf("%d초", sec);
    }
}

int main(void)
{
    Session today = {0}; // 오늘 학습 기록 (0으로 시작함)
    GhostResult result; // 학습이 끝난 후 결과 
    const char* text; // 고스트모드가 돌려준 메시지 (돌려줄게 없다면 NULL)
    int focus_min = 0; // 최고 기록에서 학습에 집중한 분 수
    int t; // 학습 시작 후 몇 초 인지 
    int i;

    SetConsoleOutputCP(CP_UTF8); // 한글이 꺠지지 않기 위해서 출력을 UTF-8로 함 

    printf("==================== 고스트 모드 ====================\n");
    
    // 최고 기록을 부른 후 타임라인을 보여줌 
    if (init_ghost("오픈소스") == 1)
    {
        printf("\n[최고 기록 타임라인] ■ 집중 □ 이탈 \n");
        printf(" ");
        for (i = 0; i < ghost_min; i++)
        {
            if (ghost_timeline[i] == 1)
            {
                printf("■");
                focus_min++; // 학습에 집중한 분을 셈 
            }
            else
            {
                printf("□");
            }
        }
        // 이탈한 분 수 = 전체 분 수 - 학습에 집중한 분 수 
        printf("\n 집중: %d분 / 이탈 %d분\n", focus_min, ghost_min - focus_min);
    }

    // 가짜로 5분(300초) 학습함
    // 1분 30초 ~ 2분 30초는 학습 이탈이고 남은 시간은 학습 
    printf("\n[학습 중 메시지]\n");
    strcpy(today.subject, "오픈소스");
    for (t = 0; t < 300; t++)
    {
        // 학습이탈 하는 동안에는 1초마다 이탈 시간을 1씩 늘림 
        if (t >= 90 && t < 150)
        {
            today.distract_sec++;
        }

        // 현재의 나와 비교해서 띄울 메시지를 가져옴 (메시지 없다면 NULL)
        text = update_ghost(&today, t);
        if (text != NULL)
        {
            // 90초 -> 1분 30초 형식으로 출력 
            printf(" ");
            print_time(t);
            printf(" %s\n", text);

            // 메시지 팝업창으로 출력 
            show_ghost_popup(text);
        }
    }

    // 학습이 끝났을 때 결과
    // 순수 학습 시간 = 전체 시간 - 학습 이탈 시간 
    today.study_sec = 300 - today.distract_sec;
    result = finish_ghost(&today);
    printf("\n[결과]\n");
    printf(" 오늘 학습 ");
    print_time(result.today_sec);
    printf("\n 최고 기록 ");
    print_time(result.best_sec);
    printf("\n");
    
    // 오늘 기록이 더 길면 갱신하고, 같거나 짧으면 유지함
    if (result.is_new == 1)
    {
        printf(" >> 최고 기록 갱신!!!!\n");
    }
    else 
    {
        printf(" >> 최고 기록 유지\n");
    }

    // 기록이 없는 과목은 "최고 기록 없습니다"가 나오는지 확인 
    printf("\n[기록 없는 과목]\n");
    init_ghost("데이터구조");

    printf("\n팝업을 확인한 뒤 Enter를 누르면 끝납니다.\n");
    getchar();

    printf("================================================\n");
 
    return 0;
}
#endif
