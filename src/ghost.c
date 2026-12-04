#include <stdio.h>
#include <stdlib.h> //malloc, free를 사용하기 위해서
#include <string.h> 
#include <windows.h>
#include "ghost.h"

#define GHOST_CHEER_TEXT "최고 기록 때는 학습 이탈 중이었는데, 지금은 집중하고 있어요! 화이팅!"
#define GHOST_PUSH_TEXT "최고 기록 때는 이 시간에 학습하고 있었어요. 다시 학습하러 가세요!"

#define GHOST_POPUP_W 360 // 팝업 가로 크기
#define GHOST_POPUP_H 90 // 팝업 세로 크기
#define GHOST_POPUP_MS 10000 // 10초(10000ms) 뒤에 사라짐 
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

static LRESULT CALLBACK ghost_popup_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_PAINT)
    {
        // 메시지 글자를 창 안에 작성하기 위해 
        PAINTSTRUCT ps;
        RECT rect;
        HDC hdc = BeginPaint(hwnd, &ps);
        wchar_t* text  = (wchar_t*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

        GetClientRect(hwnd, &rect);
        // 테두리 글자 사이의 여백
        rect.left+= 15; 
        rect.top+=15;
        rect.right-=15;
        rect.bottom -=15;

        SelectObject(hdc, GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(hdc, TRANSPARENT);

        if(text != NULL)
        {
            // 길면 줄을 바꿔서 씀 
            DrawTextW(hdc, text, -1, &rect, DT_WORDBREAK);
        }

        EndPaint(hwnd, &ps);
        return 0;
    }

    else if (msg == WM_TIMER)
    {
        // 10초 지나면 창 닫음 
        KillTimer(hwnd, 1);
        DestroyWindow(hwnd);
        return 0;
    }

    else if (msg == WM_DESTROY)
    {
        // 창이 닫힌다면 메시지 반복도 끝남 
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// 팝업 스레드가 실행하는 함수
// MessageBoxW대신 작은 창을 오른쪽 하단에 띄움. 10초 후 자동으로 닫힘 
// 창이 닫힐 때까지 이 스레드만 일하고 타이머와 학습 이탈 감지는 계속 돌아감 
static DWORD WINAPI ghost_popup_thread(LPVOID param)
{
    wchar_t* wide_text = (wchar_t*)param;
    WNDCLASSW wc = {0};
    RECT work;
    HWND hwnd;
    MSG msg;
    int x;
    int y;

   // 팝업 창의 종류 
   wc.lpfnWndProc = ghost_popup_proc;
   wc.hInstance = GetModuleHandleW(NULL);
   wc.lpszClassName = L"GhostPopup";
   wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
   wc.hCursor = LoadCursor(NULL, IDC_ARROW);
   RegisterClassW(&wc);

   SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
   x = work.right - GHOST_POPUP_W - 20;
   y = work.bottom - GHOST_POPUP_H - 20;

   // TOPMOST = 항상 위에 띄움
   // TOOLWINDOW = 작업 표시줄에 나오지 않음 
   // NOACTIVATE = 학습하던 창을 방해하지 않음 
   hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"GhostPopup", L"0:Tracker GHOST", WS_POPUP | WS_BORDER, x, y, GHOST_POPUP_W, GHOST_POPUP_H, NULL, NULL, wc.hInstance, NULL);

   if (hwnd == NULL)
   {
    free (wide_text);
    return 0;
   }


   SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)wide_text);

   ShowWindow(hwnd, SW_SHOWNOACTIVATE);
   UpdateWindow(hwnd);
   // 타이머 시작 
   SetTimer(hwnd, 1, GHOST_POPUP_MS, NULL);

   // 창이 닫힐때까지 여기에서만 메세지 처리함 
   while (GetMessageW(&msg, NULL, 0, 0) > 0)
   {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
   }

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

    // UTF-8 메세지를 윈도우가 인식할 수 있는 문자열로 바꿈 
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
