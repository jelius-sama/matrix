// kmatrix.c
// Minimal Matrix-style rain using half-width katakana, ncursesw-aware
// Build: gcc -O2 -o kmatrix kmatrix.c -lncursesw
// Run:   LANG=en_US.UTF-8 ./kmatrix   (set locale if needed)

#define _XOPEN_SOURCE_EXTENDED 1
#include <locale.h>
#include <wchar.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <ncurses.h>

static volatile sig_atomic_t do_exit = 0;
static void handle_sigint(int sig){ (void)sig; do_exit = 1; }

typedef struct {
    int x;          // column
    int y;          // head y position
    int speed;      // ticks between moves
    int tick;       // tick counter
    int len;        // length of the tail (how many visible)
    int active;     // is this column active (has a drop)
} Col;

int main(void){
    // Use user's locale (UTF-8 required)
    setlocale(LC_ALL, "");
    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);

    // half-width katakana characters (common set)
    // These are Unicode half-width katakana characters (single-column visual width).
    // They should render like ASCII columns in terminals configured for UTF-8.
    static const wchar_t kana[] =
        L"ｱｲｳｴｵｶｷｸｹｺｻｼｽｾｿﾀﾁﾂﾃﾄﾅﾆﾇﾈﾉﾊﾋﾌﾍﾎ"
        L"ﾏﾐﾑﾒﾓﾔﾕﾖﾗﾘﾙﾚﾛﾜｦﾝｧｨｩｪｫｯｬｭｮｰ";

    // init curses
    initscr();
    cbreak();
    noecho();
    nodelay(stdscr, TRUE); // non-blocking getch
    keypad(stdscr, TRUE);
    curs_set(0);
    start_color();
    use_default_colors();

    // color pairs: foreground only, black background (no wbkgdset used)
    init_pair(1, COLOR_GREEN, -1);      // normal green
    init_pair(2, COLOR_WHITE, -1);      // head bright
    init_pair(3, COLOR_GREEN, -1);      // dim green (we'll use A_DIM)

    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    // allocate columns
    Col *columns = calloc(cols, sizeof(Col));
    if (!columns) { endwin(); return 1; }

    srand((unsigned)time(NULL) ^ (unsigned)getpid());

    // initialize columns: random start positions/speeds
    for (int i = 0; i < cols; ++i) {
        columns[i].x = i;
        columns[i].active = 0;
        columns[i].y = rand() % rows;
        columns[i].speed = 1 + rand() % 3; // 1..3
        columns[i].tick = 0;
        columns[i].len = 4 + rand() % (rows/3 + 1);
    }

    // main loop
    while (!do_exit) {
        // handle resize
        int new_rows, new_cols;
        getmaxyx(stdscr, new_rows, new_cols);
        if (new_cols != cols || new_rows != rows) {
            // free and recreate columns when width changes
            free(columns);
            rows = new_rows; cols = new_cols;
            columns = calloc(cols, sizeof(Col));
            for (int i = 0; i < cols; ++i) {
                columns[i].x = i;
                columns[i].active = 0;
                columns[i].y = rand() % rows;
                columns[i].speed = 1 + rand() % 3;
                columns[i].tick = 0;
                columns[i].len = 4 + rand() % (rows/3 + 1);
            }
            clear();
        }

        // small chance to start new drops
        for (int i = 0; i < cols; ++i) {
            if (!columns[i].active) {
                if ((rand() % 100) < 6) { // ~6% chance each frame per column
                    columns[i].active = 1;
                    columns[i].y = 0;
                    columns[i].len = 4 + rand() % (rows/3 + 1);
                    columns[i].speed = 1 + rand() % 3;
                    columns[i].tick = 0;
                }
            }
        }

        // draw step: iterate columns and render their falling head + tail
        // We draw from bottom to top to avoid overwriting head with tail
        for (int i = 0; i < cols; ++i) {
            Col *c = &columns[i];
            if (!c->active) continue;

            c->tick++;
            if (c->tick < c->speed) continue;
            c->tick = 0;

            // Move head down
            int head = c->y;
            // advance
            c->y++;

            // draw head (bright white)
            if (head >= 0 && head < rows) {
                // choose a random kana glyph
                wchar_t chs[2] = { kana[rand() % (sizeof(kana)/sizeof(wchar_t) - 1)], 0 };
                attrset(COLOR_PAIR(2) | A_BOLD);
                // mvaddnwstr for single wide char (n=1)
                mvaddnwstr(head, c->x, chs, 1);
                attrset(A_NORMAL);
            }

            // draw tail behind head: from head-1 down to head - len
            for (int t = 1; t <= c->len; ++t) {
                int y = head - t;
                if (y < 0) break;
                // as tail gets older, make it dimmer
                // Use green with bold for nearer, dim for further
                wchar_t chs[2] = { kana[rand() % (sizeof(kana)/sizeof(wchar_t) - 1)], 0 };
                if (t <= 1) {
                    attrset(COLOR_PAIR(1) | A_BOLD);
                } else if (t <= c->len/2) {
                    attrset(COLOR_PAIR(1));
                } else {
                    attrset(COLOR_PAIR(3) | A_DIM);
                }
                mvaddnwstr(y, c->x, chs, 1);
                attrset(A_NORMAL);
            }

            // clear the cell just past the tail (so gaps are blank)
            int clear_y = head - c->len - 1;
            if (clear_y >= 0 && clear_y < rows) {
                // IMPORTANT: clear with ASCII space so terminal doesn't paint background blocks
                mvaddch(clear_y, c->x, ' ');
            }

            // if head moved beyond bottom, deactivate sometimes or wrap
            if (c->y - c->len > rows + 1) {
                // small chance to restart immediately, else deactivate for a while
                if ((rand() % 100) < 40) {
                    c->y = 0;
                    c->len = 4 + rand() % (rows/3 + 1);
                } else {
                    c->active = 0;
                    c->y = rand() % rows;
                }
            }
        }

        // occasionally clear a few random cells to reduce artifacts
        if ((rand() % 100) < 5) {
            int rx = rand() % cols;
            int ry = rand() % rows;
            mvaddch(ry, rx, ' ');
        }

        // present
        refresh();

        // input handling: allow quit with 'q' or Ctrl-C
        int ch = getch();
        if (ch == 'q' || ch == 'Q') break;
        // small sleep; tune for speed
        usleep(40000); // 40ms => ~25 FPS
    }

    // cleanup
    if (columns) free(columns);
    endwin();
    return 0;
}
