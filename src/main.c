#include "raylib.h"
#include "ui_color.h"
#include "gui.h"
#include "flow.h"
#include "keyword.h"

static Font font;
static Texture2D uwang;

// 화면 번호: 기존 gui_begin()에서 사용하는 번호 유지
typedef enum {
    SCREEN_MENU = 0, SCREEN_SETUP, SCREEN_HISTORY,
    SCREEN_LEVEL, SCREEN_KEYWORD, SCREEN_FLOW,
    SCREEN_RECOVER
} Screen;

// 메뉴 이름과 버튼 영역
static const char* menus[] = {
    "공부 시작", "학습 기록", "Level", "키워드 설정", "Exit"
};
static const Rectangle menu_rects[] = {
    {395, 44, 379, 100}, {395, 160, 379, 62},
    {395, 235, 379, 62}, {395, 310, 379, 62},
    {395, 395, 379, 50}
};

// 지정한 x 좌표를 기준으로 텍스트 가운데 정렬
static void center_text(const char* text, float x, float y,
                        float size, float spacing, Color color) {
    Vector2 t = MeasureTextEx(font, text, size, spacing);
    DrawTextEx(font, text, (Vector2){x - t.x / 2, y}, size, spacing, color);
}

// 공통 버튼 출력 및 클릭 확인 (임시 화면용)
static int button(Rectangle r, const char* text) {
    int hover = CheckCollisionPointRec(GetMousePosition(), r);
    DrawRectangleRounded(r, UI_ROUNDNESS, 10, hover ? UI_HOVER : UI_SURFACE);
    Vector2 pos = {r.x + 20, r.y + (r.height - UI_FONT_BODY) / 2};
    DrawTextEx(font, text, pos, UI_FONT_BODY, UI_FONT_SPACING, UI_TEXT);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// 상단 헤더
static void header(const char* title) {
    DrawRectangleRounded((Rectangle){24, 24, 752, 88}, 0.25f, 10, UI_PRIMARY);
    center_text(title, UI_WIDTH / 2.0f, 34, UI_FONT_TITLE, UI_FONT_SPACING, UI_WHITE);
    center_text("Your personal study tracker", UI_WIDTH / 2.0f, 80,
                UI_FONT_SMALL, UI_FONT_SPACING, UI_SUBTEXT);
}

// 폰트 초기화: 영문, 숫자, 특수문자, 한글 자모 및 완성형
static void load_font(void) {
    int chars[12000], n = 0;
    for (int i = 32; i <= 126; i++) chars[n++] = i;
    chars[n++] = 0x00B7;
    for (int i = 0x3131; i <= 0x318E; i++) chars[n++] = i;
    for (int i = 0xAC00; i <= 0xD7A3; i++) chars[n++] = i;

    font = LoadFontEx(UI_FONT_PATH, 64, chars, n);
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
}

// 메인 메뉴 캐릭터: 원본 비율을 유지해 310 x 310 영역에 표시
static void draw_character(void) {
    DrawRectangleRounded((Rectangle){26, 26, 345, 428}, 0.14f, 20, UI_HOVER);
    center_text("0:Tracker", 198.5f, 48, 52, 1, UI_PRIMARY);

    if (uwang.id == 0) return;
    float sx = 310.0f / uwang.width;
    float sy = 310.0f / uwang.height;
    float scale = sx < sy ? sx : sy;
    float w = uwang.width * scale, h = uwang.height * scale;
    DrawTextureEx(uwang, (Vector2){180 - w / 2, 280 - h / 2}, 0, scale, WHITE);
}

// 메뉴별 아이콘 (기존 좌표와 도형 유지)
static void draw_menu_icon(int i, Color bg) {
    switch (i) {
    case 0: // 공부 시작
        DrawTriangle((Vector2){430, 77}, (Vector2){430, 111},
                     (Vector2){459, 94}, UI_WHITE);
        break;
    case 1: // 학습 기록
        DrawRectangleLinesEx((Rectangle){422, 178, 24, 27}, 2.5f, UI_PRIMARY);
        DrawLine(428, 186, 440, 186, UI_PRIMARY);
        DrawLine(428, 193, 440, 193, UI_PRIMARY);
        DrawLine(428, 200, 437, 200, UI_PRIMARY);
        break;
    case 2: // Level
        DrawPoly((Vector2){434, 266}, 6, 17, 0, UI_PRIMARY);
        DrawLineEx((Vector2){427, 269}, (Vector2){434, 260}, 3, WHITE);
        DrawLineEx((Vector2){434, 260}, (Vector2){441, 269}, 3, WHITE);
        break;
    case 3: // 키워드 설정
        DrawPoly((Vector2){434, 341}, 8, 15, 0, UI_PRIMARY);
        DrawCircle(434, 341, 8, bg);
        DrawCircle(434, 341, 4, UI_PRIMARY);
        break;
    }
}

// 메뉴 오른쪽 화살표
static void draw_menu_arrow(Rectangle r) {
    float cy = r.y + r.height / 2;
    DrawLineEx((Vector2){738, cy - 7}, (Vector2){745, cy}, 2.5f, UI_PRIMARY);
    DrawLineEx((Vector2){745, cy}, (Vector2){738, cy + 7}, 2.5f, UI_PRIMARY);
}

// 메인 메뉴 출력: 클릭한 메뉴 번호(1~5), 없으면 0 반환
static int draw_main_menu(void) {
    draw_character();
    int selected = 0;

    for (int i = 0; i < 5; i++) {
        Rectangle r = menu_rects[i];
        int hover = CheckCollisionPointRec(GetMousePosition(), r);
        Color bg = i == 0 ? (hover ? UI_PRIMARY_DARK : UI_PRIMARY)
                          : (hover ? UI_HOVER : UI_SURFACE);
        Color fg = i == 0 ? UI_WHITE : UI_TEXT;
        float size = i == 0 ? 38 : (i == 4 ? 25 : 30);

        // 버튼 배경과 글자 위치
        DrawRectangleRounded(r, 0.25f, 20, bg);
        Vector2 t = MeasureTextEx(font, menus[i], size, 1);
        float x = (i == 0 || i == 4) ? r.x + (r.width - t.x) / 2 : 470;
        float y = r.y + (r.height - t.y) / 2;
        DrawTextEx(font, menus[i], (Vector2){x, y}, size, 1, fg);

        draw_menu_icon(i, bg);
        if (i >= 1 && i <= 3) draw_menu_arrow(r);
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) selected = i + 1;
    }
    return selected;
}

// 아직 구현되지 않은 Level 및 키워드 설정 화면
static int draw_placeholder(Screen screen) {
    header(menus[screen - 1]);
    center_text("준비 중", UI_WIDTH / 2.0f, 220,
                UI_FONT_SUBTITLE, UI_FONT_SPACING, UI_MUTED);
    return button((Rectangle){36, 397, 728, 52}, "메인으로") || IsKeyPressed(KEY_ESCAPE);
}

int main(void) {
    // 세션 번호가 바뀌므로 기록을 읽는 코드와 복구 확인보다 먼저 부름
    purgeOldRecords();

    // GUI 창 및 아이콘 초기화
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(UI_WIDTH, UI_HEIGHT, "0:Tracker");
    Image icon = LoadImage("assets/icon2.png");
    SetWindowIcon(icon);
    UnloadImage(icon);
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    // 폰트, GUI, 키워드 및 캐릭터 이미지 불러오기
    load_font();
    gui_init(font);
    load_keywords();
    uwang = LoadTexture("assets/uwang.png");
    if (uwang.id != 0) SetTextureFilter(uwang, TEXTURE_FILTER_BILINEAR);

    Screen screen = SCREEN_MENU;
    int running = 1;
    SetupState setup = {0};
    Session plan = {0};
    Session saved = {0};
    SessionFlow flow = {0};

    // 메인 반복문: 기존 화면별 입력 및 출력 순서 유지
    while (!WindowShouldClose() && running) {
        gui_begin(screen);
        ClearBackground(UI_BG);

        switch (screen) {
        case SCREEN_MENU: {
            int selected = draw_main_menu();
            if (selected == 5) running = 0;
            else if (selected > 0) {
                screen = (Screen)selected;
                if (screen == SCREEN_SETUP) {   
                    if (loadTempSession(&saved))        
                        screen = SCREEN_RECOVER;   
                    else       
                        setup_init(&setup);
                }
                else if (screen == SCREEN_HISTORY) history_init();
                else if (screen == SCREEN_LEVEL) level_init();
                else if (screen == SCREEN_KEYWORD) keyword_ui_init();
            }
            break;
        }
        case SCREEN_RECOVER: {   
            recover_draw(&saved);   
            int result = recover_update();
   
            // 이어서 학습   
            if (result == 1) {   
                flow_resume(&flow, &saved);  
                screen = SCREEN_FLOW;   
            }
   
            // 새로 시작   
            else if (result == 2) {       
                removeTempSession();       
                setup_init(&setup);      
                screen = SCREEN_SETUP;   
            }   
            break;
        }
        
        case SCREEN_SETUP: {
            setup_draw(&setup);
            int result = setup_update(&setup, &plan);
            if (result == 1) {
                flow_start(&flow, &plan);
                screen = SCREEN_FLOW;
            } else if (result == -1) screen = SCREEN_MENU;
            break;
        }
        case SCREEN_HISTORY:
            if (history_update() == -1) {
                history_close();
                screen = SCREEN_MENU;
            } else history_draw();
            break;
        case SCREEN_FLOW:
            flow_update(&flow);
            if (flow.state == FLOW_DONE) screen = SCREEN_MENU;
            else flow_draw(&flow);
            break;
        case SCREEN_LEVEL:
            if (level_update() == -1) {
                screen = SCREEN_MENU;
            } else level_draw();
            break;
        case SCREEN_KEYWORD:
            if (keyword_ui_update() == -1) {
                screen = SCREEN_MENU;
            } else keyword_ui_draw();
            break;
        }
        gui_end();
    }

    // 이미지, 폰트, 학습 기록 및 GUI 리소스 해제
    if (uwang.id != 0) UnloadTexture(uwang);
    if (font.texture.id != GetFontDefault().texture.id) UnloadFont(font);
    history_close();
    gui_close();
    CloseWindow();
    return 0;
}
