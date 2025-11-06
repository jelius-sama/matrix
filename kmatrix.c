// kmatrix.c
// Japanese Matrix rain in terminal using half-width kana
// Build: gcc -O2 -o kmatrix kmatrix.c -lncursesw
// Run:   ./kmatrix [--fps N] [--help] [--version]
// Example: ./kmatrix --fps 60

#define _XOPEN_SOURCE_EXTENDED 1
#include <locale.h>
#include <wchar.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <ncurses.h>
#include <string.h>

#define VERSION "1.1"

static volatile sig_atomic_t do_exit = 0;
static void handle_sigint(int sig){ (void)sig; do_exit = 1; }

typedef struct {
    int x, y, speed, tick, len, active;
} Col;

static const wchar_t kana[] =
    L"ｱｲｳｴｵｶｷｸｹｺｻｼｽｾｿﾀﾁﾂﾃﾄﾅﾆﾇﾈﾉﾊﾋﾌﾍﾎ"
    L"ﾏﾐﾑﾒﾓﾔﾕﾖﾗﾘﾙﾚﾛﾜｦﾝｧｨｩｪｫｯｬｭｮｰ";

static void usage(const char *prog){
    printf("Usage: %s [OPTIONS]\n\n", prog);
    printf("Options:\n");
    printf("  --fps <num>    Set frames per second (default 25)\n");
    printf("  -h, --help     Show this help and exit\n");
    printf("  -v, --version  Show version and exit\n");
}

int main(int argc, char **argv){
    int fps = 25;

    // parse args
    for (int i = 1; i < argc; ++i){
        if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")){
            usage(argv[0]);
            return 0;
        } else if (!strcmp(argv[i], "-v") || !strcmp(argv[i], "--version")){
            printf("kmatrix %s\n", VERSION);
            return 0;
        } else if (!strcmp(argv[i], "--fps")){
            if (i + 1 < argc){
                fps = atoi(argv[++i]);
                if (fps < 1) fps = 1;
                if (fps > 240) fps = 240;
            } else {
                fprintf(stderr, "Error: --fps requires a value.\n");
                return 1;
            }
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            usage(argv[0]);
            return 1;
        }
    }

    int delay = 1000000 / fps;
    setlocale(LC_ALL, "");
    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);

    initscr();
    cbreak();
    noecho();
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);
    curs_set(0);
    start_color();
    use_default_colors();

    init_pair(1, COLOR_GREEN, -1);
    init_pair(2, COLOR_WHITE, -1);
    init_pair(3, COLOR_GREEN, -1);

    int rows, cols;
    getmaxyx(stdscr, rows, cols);
    Col *columns = calloc(cols, sizeof(Col));
    if (!columns){ endwin(); return 1; }

    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    for (int i = 0; i < cols; ++i){
        columns[i].x = i;
        columns[i].active = 0; // start inactive to prevent instant congestion
        columns[i].y = 0;
        columns[i].speed = 1 + rand() % 3;
        columns[i].tick = 0;
        columns[i].len = 4 + rand() % (rows / 3 + 1);
    }

    const int kana_len = (sizeof(kana) / sizeof(wchar_t)) - 1;

    while (!do_exit){
        int new_rows, new_cols;
        getmaxyx(stdscr, new_rows, new_cols);
        if (new_cols != cols || new_rows != rows){
            free(columns);
            rows = new_rows; cols = new_cols;
            columns = calloc(cols, sizeof(Col));
            for (int i = 0; i < cols; ++i){
                columns[i].x = i;
                columns[i].active = 0;
                columns[i].y = 0;
                columns[i].speed = 1 + rand() % 3;
                columns[i].tick = 0;
                columns[i].len = 4 + rand() % (rows / 3 + 1);
            }
            clear();
        }

        // gradual spawn instead of all active at once
        for (int i = 0; i < cols; ++i){
            if (!columns[i].active && (rand() % 100) < 5){ // slower startup
                columns[i].active = 1;
                columns[i].y = 0;
                columns[i].len = 4 + rand() % (rows / 3 + 1);
                columns[i].speed = 1 + rand() % 3;
                columns[i].tick = 0;
            }
        }

        for (int i = 0; i < cols; ++i){
            Col *c = &columns[i];
            if (!c->active) continue;
            c->tick++;
            if (c->tick < c->speed) continue;
            c->tick = 0;

            int head = c->y++;
            if (head >= 0 && head < rows){
                wchar_t chs[2] = { kana[rand() % kana_len], 0 };
                attrset(COLOR_PAIR(2) | A_BOLD);
                mvaddnwstr(head, c->x, chs, 1);
            }

            for (int t = 1; t <= c->len; ++t){
                int y = head - t;
                if (y < 0) break;
                wchar_t chs[2] = { kana[rand() % kana_len], 0 };
                if (t <= 1)
                    attrset(COLOR_PAIR(1) | A_BOLD);
                else if (t <= c->len / 2)
                    attrset(COLOR_PAIR(1));
                else
                    attrset(COLOR_PAIR(3) | A_DIM);
                mvaddnwstr(y, c->x, chs, 1);
            }

            int clear_y = head - c->len - 1;
            if (clear_y >= 0 && clear_y < rows)
                mvaddch(clear_y, c->x, ' ');

            if (c->y - c->len > rows + 1){
                if ((rand() % 100) < 30){
                    c->y = 0;
                    c->len = 4 + rand() % (rows / 3 + 1);
                } else {
                    c->active = 0;
                }
            }
        }

        refresh();
        int ch = getch();
        if (ch == 'q' || ch == 'Q') break;
        usleep(delay);
    }

    free(columns);
    endwin();
    return 0;
}
