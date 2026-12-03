// M3 기록 파일. 세션(M1)과 창 전환(M2)은 파일 끝에 한 줄씩 붙이고
// 키워드, 과목 목록은 통째로 덮어씀. 칸 순서는 RULES.md 파일 형식 그대로
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
// MoveFileExA용. raylib.h를 안 쓰는 파일이라 같이 넣어도 됨
#include <windows.h>
#include "common.h"

#define SESSION_FIELDS 8
// 세션 줄은 모든 칸을 최대로 채워도 210바이트 안쪽. 키워드, 과목 줄은 더 짧음
// 주의: 창 전환 줄은 제목만 768바이트라 읽을 때는 더 큰 버퍼가 필요함
#define LINE_BUF_SIZE 512
#define LOG_FIELDS 5
// 제목 768바이트에 나머지 칸을 다 채워도 50바이트 안쪽
#define LOG_LINE_BUF_SIZE 1024
#define KEYWORD_BUF (MAX_KEYWORD_LEN * 3 + 1)
#define SUBJECT_BUF (MAX_SUBJECT_LEN * 3 + 1)
// 달마다 일수가 달라서 한 달은 30일로 고정
#define RECORD_KEEP_DAYS 30
#define SESSIONS_TMP "sessions.tmp"
#define WINDOW_LOG_TMP "window_log.tmp"
#define TEMP_TMP "temp_session.tmp"

// keyword.c의 기본 이탈 키워드와 같게 맞춤
static const char default_distract[][KEYWORD_BUF] = {
    "YouTube", "카카오톡", "Instagram", "Facebook"
};
static const char default_allow[][KEYWORD_BUF] = { "강의", "인강" };

// 문자열 칸에 탭, 줄바꿈이 섞이면 칸이 밀려서 그 줄을 못 읽게 됨
// 창 제목은 프로그램마다 달라서 실제로 탭이 들어 있을 수 있음
static void writeField(FILE* fp, const char* text)
{
    for (; *text != '\0'; text++) {
        fputc(strchr("\t\r\n", *text) ? ' ' : *text, fp);
    }
}

// 디스크가 꽉 차는 등 쓰기가 실패해도 열기는 성공하므로 따로 확인함
static int finishWrite(FILE* fp)
{
    int ok = !ferror(fp);

    if (fclose(fp) != 0) {
        ok = 0;
    }
    return ok;
}

// fgets가 버퍼에서 끊은 줄이면 나머지를 버리고 1. 안 버리면 뒷부분이 다음 줄로 읽힘
static int skipLongLine(FILE* fp, const char* line)
{
    int c;

    if (strchr(line, '\n') != NULL || feof(fp)) {
        return 0;
    }
    while ((c = fgetc(fp)) != '\n' && c != EOF) {
    }
    return 1;
}

// 칸 수가 안 맞는 줄(쓰다가 끊긴 줄 등)은 0을 돌려서 건너뛰게 함
static int parseSession(char* line, Session* s)
{
    char* fields[SESSION_FIELDS];
    char* next = NULL;
    char* tok;
    int n = 0;

    line[strcspn(line, "\r\n")] = '\0';
    for (tok = strtok_s(line, "\t", &next); tok != NULL; tok = strtok_s(NULL, "\t", &next)) {
        if (n == SESSION_FIELDS) {
            return 0;
        }
        fields[n++] = tok;
    }
    if (n != SESSION_FIELDS) {
        return 0;
    }

    s->session_num = atoi(fields[0]);
    strncpy_s(s->date, sizeof(s->date), fields[1], _TRUNCATE);
    strncpy_s(s->subject, sizeof(s->subject), fields[2], _TRUNCATE);
    s->goal_min = atoi(fields[3]);
    s->study_sec = atoi(fields[4]);
    s->distract_sec = atoi(fields[5]);
    s->distract_count = atoi(fields[6]);
    s->goal_achieved = atoi(fields[7]);
    return 1;
}

// 줄 수 + 1로 하면 깨진 줄이 있을 때 번호가 겹쳐서, 가장 큰 번호 + 1로 함
int getNextSessionNum(void)
{
    FILE* fp;
    char line[LINE_BUF_SIZE];
    int num;
    int max_num = 0;

    if (fopen_s(&fp, FILE_SESSIONS, "r") != 0) {
        return 1;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (skipLongLine(fp, line)) {
            continue;
        }
        if (sscanf_s(line, "%d", &num) == 1 && num > max_num) {
            max_num = num;
        }
    }
    fclose(fp);
    return max_num + 1;
}

static void writeSession(FILE* fp, const Session* s)
{
    fprintf(fp, "%d\t%s\t", s->session_num, s->date);
    writeField(fp, s->subject);
    fprintf(fp, "\t%d\t%d\t%d\t%d\t%d\n", s->goal_min, s->study_sec,
            s->distract_sec, s->distract_count, s->goal_achieved);
}

int saveSession(const Session* s)
{
    FILE* fp;

    if (fopen_s(&fp, FILE_SESSIONS, "a") != 0) {
        return 0;
    }
    writeSession(fp, s);
    return finishWrite(fp);
}

int saveTempSession(const Session* s)
{
    FILE* fp;

    if (fopen_s(&fp, FILE_TEMP, "w") != 0) {
        return 0;
    }
    writeSession(fp, s);
    return finishWrite(fp);
}

// 형식이 틀린 파일도 여기서 지우지 않음. 지울지는 M1이 정함
int loadTempSession(Session* s)
{
    FILE* fp;
    char line[LINE_BUF_SIZE];
    int ok;

    if (fopen_s(&fp, FILE_TEMP, "r") != 0) {
        return 0;
    }
    ok = fgets(line, sizeof(line), fp) != NULL && parseSession(line, s);
    fclose(fp);
    return ok;
}

// M1이 Q 종료 뒤와 저장 뒤에 두 번 부를 수 있어서 파일이 없어도 오류로 보지 않음
void removeTempSession(void)
{
    remove(FILE_TEMP);
}

static void writeWindowLog(FILE* fp, int session_num, const WindowLog* log)
{
    fprintf(fp, "%d\t%s\t", session_num, log->switch_time);
    writeField(fp, log->window_title);
    fprintf(fp, "\t%d\t%d\n", log->stay_sec, log->is_distract);
}

int saveWindowLog(int session_num, const WindowLog* log)
{
    FILE* fp;

    if (fopen_s(&fp, FILE_WINDOW_LOG, "a") != 0) {
        return 0;
    }
    writeWindowLog(fp, session_num, log);
    return finishWrite(fp);
}

// date, subject가 NULL이면 그 조건으로는 거르지 않음
static int loadMatching(const char* date, const char* subject, Session* list, int max)
{
    FILE* fp;
    char line[LINE_BUF_SIZE];
    Session s;
    int count = 0;

    // 아직 한 번도 저장 안 했으면 파일이 없음. 기록 0개로 봄
    if (fopen_s(&fp, FILE_SESSIONS, "r") != 0) {
        return 0;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (skipLongLine(fp, line) || !parseSession(line, &s)) {
            continue;
        }
        if ((date != NULL && strcmp(s.date, date) != 0)
            || (subject != NULL && strcmp(s.subject, subject) != 0)) {
            continue;
        }
        if (count < max) {
            list[count] = s;
        }
        count++;
    }
    fclose(fp);
    return count;
}

int loadSessions(Session* list, int max)
{
    return loadMatching(NULL, NULL, list, max);
}

int findSessionsByDate(const char* date, Session* list, int max)
{
    return loadMatching(date, NULL, list, max);
}

int findSessionsBySubject(const char* subject, Session* list, int max)
{
    return loadMatching(NULL, subject, list, max);
}

// 제목이 빈 창이면 탭이 두 개 붙는데 strtok_s는 빈 칸을 건너뛰어 칸이 밀림. 그래서 직접 나눔
static int parseWindowLog(char* line, int* session_num, WindowLog* log)
{
    char* fields[LOG_FIELDS];
    int n = 1;

    line[strcspn(line, "\r\n")] = '\0';
    fields[0] = line;
    for (; *line != '\0'; line++) {
        if (*line != '\t') {
            continue;
        }
        if (n == LOG_FIELDS) {
            return 0;
        }
        *line = '\0';
        fields[n++] = line + 1;
    }
    if (n != LOG_FIELDS) {
        return 0;
    }

    *session_num = atoi(fields[0]);
    strncpy_s(log->switch_time, sizeof(log->switch_time), fields[1], _TRUNCATE);
    strncpy_s(log->window_title, sizeof(log->window_title), fields[2], _TRUNCATE);
    log->stay_sec = atoi(fields[3]);
    log->is_distract = atoi(fields[4]);
    return 1;
}

int loadWindowLogs(int session_num, WindowLog* list, int max)
{
    FILE* fp;
    char line[LOG_LINE_BUF_SIZE];
    WindowLog log;
    int num;
    int count = 0;

    if (fopen_s(&fp, FILE_WINDOW_LOG, "r") != 0) {
        return 0;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (skipLongLine(fp, line) || !parseWindowLog(line, &num, &log) || num != session_num) {
            continue;
        }
        if (count < max) {
            list[count] = log;
        }
        count++;
    }
    fclose(fp);
    return count;
}

// date가 YYYY-MM-DD라서 이 문자열과 strcmp로 비교하면 됨
static int makeCutoffDate(char* cutoff, size_t size)
{
    time_t now = time(NULL);
    struct tm day;

    if (localtime_s(&day, &now) != 0) {
        return 0;
    }
    day.tm_mday -= RECORD_KEEP_DAYS;
    day.tm_hour = 12;
    day.tm_isdst = -1;
    if (mktime(&day) == -1) {
        return 0;
    }
    return strftime(cutoff, size, "%Y-%m-%d", &day) != 0;
}

// old_nums[i]의 새 번호는 i + 1
typedef struct {
    int* old_nums;
    int count;
    int cap;
} NumMap;

static int addNum(NumMap* map, int old_num)
{
    int* grown;

    if (map->count == map->cap) {
        map->cap = map->cap == 0 ? 64 : map->cap * 2;
        grown = realloc(map->old_nums, map->cap * sizeof(int));
        if (grown == NULL) {
            return 0;
        }
        map->old_nums = grown;
    }
    map->old_nums[map->count++] = old_num;
    return map->count;
}

// 지운 세션 번호면 0
static int findNewNum(const NumMap* map, int old_num)
{
    int i;

    for (i = 0; i < map->count; i++) {
        if (map->old_nums[i] == old_num) {
            return i + 1;
        }
    }
    return 0;
}

// 파일이 없으면 빈 파일로 봄. 잠겨서 못 여는 경우까지 빈 파일로 보면 덮어써서 기록이 날아감
static int openSource(FILE** fp, const char* file)
{
    errno_t err = fopen_s(fp, file, "r");

    if (err == ENOENT) {
        *fp = NULL;
        return 1;
    }
    return err == 0;
}

static int rewriteSessions(const char* cutoff, NumMap* map, int* removed, int* changed)
{
    FILE* in;
    FILE* out;
    char line[LINE_BUF_SIZE];
    Session s;

    if (!openSource(&in, FILE_SESSIONS)) {
        return 0;
    }
    if (fopen_s(&out, SESSIONS_TMP, "w") != 0) {
        if (in != NULL) {
            fclose(in);
        }
        return 0;
    }
    while (in != NULL && fgets(line, sizeof(line), in) != NULL) {
        // 못 읽는 줄은 옛 번호가 새 번호와 겹칠 수 있고 어떤 조회에도 안 잡혀서 버림
        if (skipLongLine(in, line) || !parseSession(line, &s)) {
            *changed = 1;
            continue;
        }
        if (strcmp(s.date, cutoff) < 0) {
            (*removed)++;
            *changed = 1;
            continue;
        }
        if (!addNum(map, s.session_num)) {
            fclose(in);
            fclose(out);
            return 0;
        }
        if (s.session_num != map->count) {
            *changed = 1;
        }
        s.session_num = map->count;
        writeSession(out, &s);
    }
    if (in != NULL) {
        fclose(in);
    }
    return finishWrite(out);
}

// 복구 대기 중인 세션도 창 전환 기록은 이미 그 번호로 저장돼 있어서 같이 바꿈
static int rewriteTemp(NumMap* map, int* has_temp)
{
    FILE* out;
    Session s;

    *has_temp = loadTempSession(&s);
    if (!*has_temp) {
        return 1;
    }
    // 저장 직후 꺼져서 sessions.txt에 이미 있는 번호면 그 번호를 따라감
    if (findNewNum(map, s.session_num) == 0 && !addNum(map, s.session_num)) {
        return 0;
    }
    s.session_num = findNewNum(map, s.session_num);
    if (fopen_s(&out, TEMP_TMP, "w") != 0) {
        return 0;
    }
    writeSession(out, &s);
    return finishWrite(out);
}

static int rewriteWindowLogs(const NumMap* map)
{
    FILE* in;
    FILE* out;
    char line[LOG_LINE_BUF_SIZE];
    WindowLog log;
    int num;
    int new_num;

    if (!openSource(&in, FILE_WINDOW_LOG)) {
        return 0;
    }
    if (fopen_s(&out, WINDOW_LOG_TMP, "w") != 0) {
        if (in != NULL) {
            fclose(in);
        }
        return 0;
    }
    while (in != NULL && fgets(line, sizeof(line), in) != NULL) {
        if (skipLongLine(in, line) || !parseWindowLog(line, &num, &log)) {
            continue;
        }
        new_num = findNewNum(map, num);
        if (new_num != 0) {
            writeWindowLog(out, new_num, &log);
        }
    }
    if (in != NULL) {
        fclose(in);
    }
    return finishWrite(out);
}

int purgeOldRecords(void)
{
    char cutoff[11];
    NumMap map = {0};
    int removed = 0;
    int changed = 0;
    int has_temp = 0;
    int ok;

    if (!makeCutoffDate(cutoff, sizeof(cutoff))) {
        return -1;
    }
    ok = rewriteSessions(cutoff, &map, &removed, &changed);
    // 지울 것도 없고 번호도 이미 1부터 이어지면 켤 때마다 다시 쓰지 않음
    if (ok && !changed) {
        remove(SESSIONS_TMP);
        free(map.old_nums);
        return 0;
    }
    ok = ok && rewriteTemp(&map, &has_temp) && rewriteWindowLogs(&map);
    free(map.old_nums);

    // rename은 있는 파일을 못 덮어써서 MoveFileExA를 씀. 세 파일을 다 쓴 뒤에 바꿔서
    // 쓰다 실패하면 원본은 그대로 남음
    // 주의: 바꾸는 도중에 꺼지면 세션과 창 전환 기록의 번호가 어긋남
    ok = ok && MoveFileExA(WINDOW_LOG_TMP, FILE_WINDOW_LOG, MOVEFILE_REPLACE_EXISTING)
            && (!has_temp || MoveFileExA(TEMP_TMP, FILE_TEMP, MOVEFILE_REPLACE_EXISTING))
            && MoveFileExA(SESSIONS_TMP, FILE_SESSIONS, MOVEFILE_REPLACE_EXISTING);
    if (!ok) {
        remove(SESSIONS_TMP);
        remove(WINDOW_LOG_TMP);
        remove(TEMP_TMP);
        return -1;
    }
    return removed;
}

int getPrevDayStudySec(const char* date)
{
    struct tm day = {0};
    char prev[11];
    Session* list;
    int count;
    int found;
    int total = 0;
    int i;

    if (sscanf_s(date, "%d-%d-%d", &day.tm_year, &day.tm_mon, &day.tm_mday) != 3) {
        return -1;
    }
    day.tm_year -= 1900;
    day.tm_mon -= 1;
    // 1일에서 빼면 0일이 되는데 mktime이 전달 말일로 맞춰 줌 (윤년 포함)
    day.tm_mday -= 1;
    day.tm_hour = 12;
    day.tm_isdst = -1;
    if (mktime(&day) == -1) {
        return -1;
    }
    strftime(prev, sizeof(prev), "%Y-%m-%d", &day);

    // 하루 세션 수에 상한이 없어서 개수를 먼저 세고 그만큼 잡음
    count = findSessionsByDate(prev, NULL, 0);
    if (count == 0) {
        return -1;
    }
    list = malloc(count * sizeof(Session));
    if (list == NULL) {
        return -1;
    }
    // 두 번 읽는 사이에 다른 창에서 저장하면 개수가 달라짐. 채운 칸까지만 더함
    found = findSessionsByDate(prev, list, count);
    if (found < count) {
        count = found;
    }
    for (i = 0; i < count; i++) {
        total += list[i].study_sec;
    }
    free(list);
    return total;
}

// 최고 기록은 따로 저장하지 않고 부를 때마다 sessions.txt에서 찾음.
// 새 세션이 저장되면 다음 호출부터 바로 반영됨
int findBestSession(const char* subject, Session* best)
{
    Session* list;
    int count;
    int found;
    int i;
    int best_i = 0;

    count = findSessionsBySubject(subject, NULL, 0);
    if (count == 0) {
        return 0;
    }
    list = malloc(count * sizeof(Session));
    if (list == NULL) {
        return 0;
    }
    found = findSessionsBySubject(subject, list, count);
    if (found < count) {
        count = found;
    }
    // 시간이 같으면 먼저 세운 기록을 남김
    for (i = 1; i < count; i++) {
        if (list[i].study_sec > list[best_i].study_sec) {
            best_i = i;
        }
    }
    if (count > 0) {
        *best = list[best_i];
    }
    free(list);
    return count > 0;
}

// 키워드와 과목은 배열 한 칸 크기만 달라서 width로 받아 같이 씀
static int writeLines(const char* file, const char* list, size_t width, int count)
{
    FILE* fp;
    int i;

    if (fopen_s(&fp, file, "w") != 0) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        writeField(fp, list + i * width);
        fputc('\n', fp);
    }
    return finishWrite(fp);
}

// 파일이 없으면 -1. 빈 파일(0개)과 구분해야 기본값을 넣을지 정할 수 있음
static int readLines(const char* file, char* list, size_t width, int max)
{
    FILE* fp;
    char line[LINE_BUF_SIZE];
    int count = 0;

    if (fopen_s(&fp, file, "r") != 0) {
        return -1;
    }
    while (count < max && fgets(line, sizeof(line), fp) != NULL) {
        if (skipLongLine(fp, line)) {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        // 빈 줄은 메모장으로 고치다 생기기 쉬움. 너무 긴 줄은 자르면 한글이 깨져서 버림
        if (line[0] == '\0' || strlen(line) >= width) {
            continue;
        }
        strcpy_s(list + count * width, width, line);
        count++;
    }
    fclose(fp);
    return count;
}

int saveKeywords(const char* file, char list[][KEYWORD_BUF], int count)
{
    return writeLines(file, list[0], KEYWORD_BUF, count);
}

int loadKeywords(const char* file, char list[][KEYWORD_BUF], int max)
{
    const char (*defaults)[KEYWORD_BUF] = NULL;
    int default_count = 0;
    int count = readLines(file, list[0], KEYWORD_BUF, max);

    if (count < 0) {
        count = 0;
        if (strcmp(file, FILE_DISTRACT_KEYWORDS) == 0) {
            defaults = default_distract;
            default_count = sizeof(default_distract) / sizeof(default_distract[0]);
        } else if (strcmp(file, FILE_ALLOW_KEYWORDS) == 0) {
            defaults = default_allow;
            default_count = sizeof(default_allow) / sizeof(default_allow[0]);
        }
        for (; count < default_count && count < max; count++) {
            strcpy_s(list[count], KEYWORD_BUF, defaults[count]);
        }
        // 파일을 못 만들어도 기본값으로 감지는 돌아가야 해서 실패를 무시함
        saveKeywords(file, list, count);
    }
    return count;
}

// 과목은 기본값이 없음. 파일이 없으면 0개이고, 처음 저장할 때 파일이 생김
int loadSubjects(char list[][SUBJECT_BUF], int max)
{
    int count = readLines(FILE_SUBJECTS, list[0], SUBJECT_BUF, max);

    return count < 0 ? 0 : count;
}

int saveSubjects(char list[][SUBJECT_BUF], int count)
{
    return writeLines(FILE_SUBJECTS, list[0], SUBJECT_BUF, count);
}

// 파일은 있는데 숫자가 아니면 -1. 0점으로 읽으면 point()가 그 위에 덮어써서 점수가 날아감
int loadPoints(void)
{
    FILE* fp;
    int total_points;
    int ok;

    if (fopen_s(&fp, FILE_POINTS, "r") != 0) {
        return 0;
    }
    ok = fscanf_s(fp, "%d", &total_points) == 1;
    fclose(fp);
    return ok ? total_points : -1;
}

int savePoints(int total_points)
{
    FILE* fp;

    if (fopen_s(&fp, FILE_POINTS, "w") != 0) {
        return 0;
    }
    fprintf(fp, "%d\n", total_points);
    return finishWrite(fp);
}
