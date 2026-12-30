#include <gb/gb.h>
#include <stdio.h>
#include <string.h>

/*
 * PocketSheet GB - Version 1.0
 * GBDK-2020 / Original Game Boy
 *
 * Current prototype:
 * - Main menu
 * - Three in-memory sheets (10 columns x 20 rows)
 * - Cell navigation and basic character editing
 * - Print preview
 * - Help and About screens
 *
 * Not yet implemented: formulas, persistent saves, physical printer protocol.
 */

#define SHEET_COUNT 3
#define ROW_COUNT   20
#define COL_COUNT   10
#define CELL_LENGTH 8
#define VIEW_ROWS   13
#define VIEW_COLS   5
#define MAX_MENU    7

#define SCREEN_MENU   0
#define SCREEN_GRID   1
#define SCREEN_EDITOR 2
#define SCREEN_PRINT  3
#define SCREEN_HELP   4
#define SCREEN_ABOUT  5
#define SCREEN_INFO   6

static char sheets[SHEET_COUNT][ROW_COUNT][COL_COUNT][CELL_LENGTH + 1];

static UINT8 screen = SCREEN_MENU;
static UINT8 selected_sheet = 0;
static UINT8 selected_row = 0;
static UINT8 selected_col = 0;
static UINT8 first_row = 0;
static UINT8 first_col = 0;
static UINT8 menu_selection = 0;

static char edit_buffer[CELL_LENGTH + 1];
static UINT8 edit_position = 0;
static UINT8 edit_character = 0;

static const char character_set[] =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "0123456789"
    ".+-*/=():,";

#define CHARACTER_COUNT ((UINT8)(sizeof(character_set) - 1))

static const char *menu_items[MAX_MENU] = {
    "NEW SPREADSHEET",
    "OPEN SHEET",
    "CALCULATOR",
    "PRINT",
    "SETTINGS",
    "HELP",
    "ABOUT"
};

static void print_at(UINT8 x, UINT8 y, const char *text) {
    gotoxy(x, y);
    printf("%s", text);
}

static void clear_screen(void) {
    cls();
}

/* Wait for a fresh press, then wait for release. */
static UINT8 wait_button(void) {
    UINT8 keys;

    while (joypad() != 0) {
        wait_vbl_done();
    }

    do {
        wait_vbl_done();
        keys = joypad();
    } while (keys == 0);

    while (joypad() != 0) {
        wait_vbl_done();
    }

    return keys;
}

static void update_viewport(void) {
    if (selected_row < first_row) {
        first_row = selected_row;
    }
    if (selected_row >= first_row + VIEW_ROWS) {
        first_row = selected_row - VIEW_ROWS + 1;
    }
    if (selected_col < first_col) {
        first_col = selected_col;
    }
    if (selected_col >= first_col + VIEW_COLS) {
        first_col = selected_col - VIEW_COLS + 1;
    }
}

static void clear_current_sheet(void) {
    UINT8 r, c;

    for (r = 0; r < ROW_COUNT; ++r) {
        for (c = 0; c < COL_COUNT; ++c) {
            sheets[selected_sheet][r][c][0] = '\0';
        }
    }
}

static void draw_menu(void) {
    UINT8 i;

    clear_screen();
    print_at(2, 1, "POCKETSHEET GB");
    print_at(1, 3, "------------------");

    for (i = 0; i < MAX_MENU; ++i) {
        gotoxy(1, 5 + i);
        printf("%c%s", (i == menu_selection) ? '>' : ' ', menu_items[i]);
    }

    print_at(1, 14, "------------------");
    print_at(2, 16, "VERSION 1.0");
    print_at(1, 17, "A:SELECT B:BACK");
}

static void draw_grid(void) {
    UINT8 r, c;
    UINT8 screen_row, screen_col;
    char value[CELL_LENGTH + 1];

    print_at(0, 0, "POCKETSHEET GB     ");
    gotoxy(0, 1);
    printf("SHEET %u/3", selected_sheet + 1);
    print_at(11, 1, "SEL:SWITCH");

    gotoxy(0, 2);
    printf("   ");
    for (c = 0; c < VIEW_COLS; ++c) {
        screen_col = first_col + c;
        printf("%c  ", 'A' + screen_col);
    }

    for (r = 0; r < VIEW_ROWS; ++r) {
        screen_row = first_row + r;
        gotoxy(0, 3 + r);

        if (screen_row + 1 < 10) {
            printf("0%u ", screen_row + 1);
        } else {
            printf("%u ", screen_row + 1);
        }

        for (c = 0; c < VIEW_COLS; ++c) {
            screen_col = first_col + c;
            strcpy(value, sheets[selected_sheet][screen_row][screen_col]);

            if (selected_row == screen_row && selected_col == screen_col) {
                printf("[%c]", value[0] ? value[0] : ' ');
            } else {
                printf("%c%c%c",
                    value[0] ? value[0] : ' ',
                    value[1] ? value[1] : ' ',
                    value[2] ? value[2] : ' ');
            }
        }
    }

    gotoxy(0, 16);
    printf("CELL %c%u          ", 'A' + selected_col, selected_row + 1);
    print_at(0, 17, "A:EDIT B:MENU SEL:SHEET");
}

static void draw_editor(void) {
    clear_screen();
    print_at(2, 1, "EDIT CELL");

    gotoxy(1, 4);
    printf("CELL: %c%u", 'A' + selected_col, selected_row + 1);

    print_at(1, 7, "VALUE:");
    gotoxy(1, 9);
    printf("%.8s", edit_buffer);

    gotoxy(1, 12);
    printf("CHAR: %c", character_set[edit_character]);

    print_at(1, 14, "UP/DOWN:CHAR");
    print_at(1, 15, "LEFT/RIGHT:MOVE");
    print_at(0, 17, "A:NEXT START:SAVE B:DEL");
}

static void begin_editing(void) {
    UINT8 i;

    strcpy(edit_buffer, sheets[selected_sheet][selected_row][selected_col]);
    edit_position = (UINT8)strlen(edit_buffer);
    if (edit_position >= CELL_LENGTH) {
        edit_position = CELL_LENGTH - 1;
    }

    edit_character = 0;
    if (edit_buffer[edit_position] != '\0') {
        for (i = 0; i < CHARACTER_COUNT; ++i) {
            if (character_set[i] == edit_buffer[edit_position]) {
                edit_character = i;
                break;
            }
        }
    }

    screen = SCREEN_EDITOR;
    draw_editor();
}

static void save_editing(void) {
    strcpy(sheets[selected_sheet][selected_row][selected_col], edit_buffer);
    screen = SCREEN_GRID;
    draw_grid();
}

static void process_editor(void) {
    UINT8 key;
    UINT8 i;

    key = wait_button();

    if (key & J_UP) {
        edit_character++;
        if (edit_character >= CHARACTER_COUNT) edit_character = 0;
        edit_buffer[edit_position] = character_set[edit_character];
        if (edit_position < CELL_LENGTH) edit_buffer[edit_position + 1] = '\0';
        draw_editor();

    } else if (key & J_DOWN) {
        if (edit_character == 0) edit_character = CHARACTER_COUNT - 1;
        else edit_character--;
        edit_buffer[edit_position] = character_set[edit_character];
        if (edit_position < CELL_LENGTH) edit_buffer[edit_position + 1] = '\0';
        draw_editor();

    } else if (key & J_LEFT) {
        if (edit_position > 0) edit_position--;
        draw_editor();

    } else if (key & J_RIGHT) {
        if (edit_position < CELL_LENGTH - 1) edit_position++;
        draw_editor();

    } else if (key & J_A) {
        if (edit_position < CELL_LENGTH - 1) {
            edit_position++;
            edit_character = 0;

            if (edit_buffer[edit_position] != '\0') {
                for (i = 0; i < CHARACTER_COUNT; ++i) {
                    if (character_set[i] == edit_buffer[edit_position]) {
                        edit_character = i;
                        break;
                    }
                }
            } else {
                edit_buffer[edit_position] = ' ';
                edit_buffer[edit_position + 1] = '\0';
            }
        }
        draw_editor();

    } else if (key & J_B) {
        if (edit_position > 0) {
            edit_buffer[edit_position] = '\0';
            edit_position--;
            edit_character = 0;
            draw_editor();
        } else {
            screen = SCREEN_GRID;
            draw_grid();
        }

    } else if (key & J_START) {
        save_editing();
    }
}

static void process_grid(void) {
    UINT8 key = wait_button();

    if (key & J_UP) {
        if (selected_row > 0) selected_row--;
    } else if (key & J_DOWN) {
        if (selected_row < ROW_COUNT - 1) selected_row++;
    } else if (key & J_LEFT) {
        if (selected_col > 0) selected_col--;
    } else if (key & J_RIGHT) {
        if (selected_col < COL_COUNT - 1) selected_col++;
    } else if (key & J_A) {
        begin_editing();
        return;
    } else if ((key & J_B) || (key & J_START)) {
        screen = SCREEN_MENU;
        draw_menu();
        return;
    } else if (key & J_SELECT) {
        selected_sheet++;
        if (selected_sheet >= SHEET_COUNT) selected_sheet = 0;
    }

    update_viewport();
    draw_grid();
}

static void draw_print_preview(void) {
    UINT8 r, c;
    UINT8 screen_row;

    clear_screen();
    print_at(2, 0, "PRINT PREVIEW");

    gotoxy(0, 1);
    printf("SHEET %u", selected_sheet + 1);
    print_at(0, 2, "   A B C D E");

    for (r = 0; r < 13; ++r) {
        screen_row = first_row + r;
        gotoxy(0, 3 + r);

        if (screen_row >= ROW_COUNT) {
            printf("                   ");
            continue;
        }

        if (screen_row + 1 < 10) printf("0%u ", screen_row + 1);
        else printf("%u ", screen_row + 1);

        for (c = 0; c < 5; ++c) {
            char ch = sheets[selected_sheet][screen_row][c][0];
            printf("%c ", ch ? ch : '-');
        }
    }

    print_at(0, 16, "PREVIEW PAGE");
    print_at(0, 17, "B:BACK START:NEXT");
}

static void process_print(void) {
    UINT8 key = wait_button();

    if (key & J_B) {
        screen = SCREEN_MENU;
        draw_menu();
    } else if (key & J_START) {
        first_row = (first_row == 0) ? 13 : 0;
        draw_print_preview();
    }
}

static void draw_help(void) {
    clear_screen();
    print_at(5, 0, "HELP");
    print_at(0, 2, "D-PAD: MOVE CELL");
    print_at(0, 4, "A: EDIT CELL");
    print_at(0, 6, "B: BACK / DELETE");
    print_at(0, 8, "START: MENU / SAVE");
    print_at(0, 10, "SELECT: SWITCH SHEET");
    print_at(0, 12, "UP/DOWN: EDIT CHAR");
    print_at(0, 14, "LEFT/RIGHT: EDIT POS");
    print_at(0, 17, "B: RETURN");
}

static void draw_about(void) {
    clear_screen();
    print_at(3, 1, "POCKETSHEET GB");
    print_at(2, 4, "VERSION 1.0");
    print_at(1, 7, "GAME BOY SPREADSHEET");
    print_at(1, 10, "MADE WITH GBDK-2020");
    print_at(1, 14, "ORIGINAL GAME BOY");
    print_at(1, 17, "B: RETURN");
}

static void draw_info(void) {
    clear_screen();

    if (menu_selection == 2) {
        print_at(3, 2, "CALCULATOR");
        print_at(1, 6, "PLANNED FOR V1.7");
    } else {
        print_at(3, 2, "SETTINGS");
        print_at(1, 6, "PLANNED FOR V1.7");
    }

    print_at(1, 17, "B: RETURN");
}

static void process_menu(void) {
    UINT8 key = wait_button();

    if (key & J_UP) {
        if (menu_selection > 0) menu_selection--;
        draw_menu();

    } else if (key & J_DOWN) {
        if (menu_selection < MAX_MENU - 1) menu_selection++;
        draw_menu();

    } else if (key & J_A) {
        switch (menu_selection) {
            case 0:
                clear_current_sheet();
                selected_row = 0;
                selected_col = 0;
                first_row = 0;
                first_col = 0;
                screen = SCREEN_GRID;
                draw_grid();
                break;

            case 1:
                screen = SCREEN_GRID;
                draw_grid();
                break;

            case 2:
            case 4:
                screen = SCREEN_INFO;
                draw_info();
                break;

            case 3:
                first_row = 0;
                screen = SCREEN_PRINT;
                draw_print_preview();
                break;

            case 5:
                screen = SCREEN_HELP;
                draw_help();
                break;

            case 6:
                screen = SCREEN_ABOUT;
                draw_about();
                break;
        }
    }
}

void main(void) {
    DISPLAY_OFF;
    clear_screen();
    SHOW_BKG;
    DISPLAY_ON;

    screen = SCREEN_MENU;
    selected_sheet = 0;
    selected_row = 0;
    selected_col = 0;
    first_row = 0;
    first_col = 0;
    menu_selection = 0;

    draw_menu();

    while (1) {
        switch (screen) {
            case SCREEN_MENU:
                process_menu();
                break;

            case SCREEN_GRID:
                process_grid();
                break;

            case SCREEN_EDITOR:
                process_editor();
                break;

            case SCREEN_PRINT:
                process_print();
                break;

            case SCREEN_HELP:
            case SCREEN_ABOUT:
            case SCREEN_INFO:
                if (wait_button() & J_B) {
                    screen = SCREEN_MENU;
                    draw_menu();
                }
                break;

            default:
                screen = SCREEN_MENU;
                draw_menu();
                break;
        }
    }
}
