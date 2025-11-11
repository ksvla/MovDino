#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>  // Для sleep на Unix
#include <windows.h> // Для Sleep на Windows

#define MAX_WIDTH 100
#define MAX_HEIGHT 100

// Структура для хранения состояния поля и динозавра
typedef struct {
    char field[MAX_HEIGHT][MAX_WIDTH];  // игровое поле
    int width, height;                  // размеры поля
    int dino_x, dino_y;                 // координаты динозавра (-1, -1 если ещё не задан)
    int has_dino;                       // флаг: задан ли динозавр
} GameState;

// Структура для хранения опций командной строки
typedef struct {
    int interval;       // задержка между обновлениями (в секундах)
    int no_display;     // отключить визуализацию
    int no_save;        // отключить сохранение в файл
} Options;

// Инициализация пустого поля
void init_field(GameState* state) {
    for (int y = 0; y < state->height; y++) {
        for (int x = 0; x < state->width; x++) {
            state->field[y][x] = '_';
        }
    }
    state->dino_x = -1;
    state->dino_y = -1;
    state->has_dino = 0;
}

// Вывод поля в консоль
void print_field(GameState* state) {
    for (int y = 0; y < state->height; y++) {
        for (int x = 0; x < state->width; x++) {
            putchar(state->field[y][x]);
        }
        putchar('\n');
    }
    putchar('\n');
}

// Очистка консоли
void clear_console() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

// Задержка в секундах
void delay_seconds(int seconds) {
#ifdef _WIN32
    Sleep(seconds * 1000);  
#else
    sleep(seconds);
#endif
}

// Убирает символы новой строки из конца строки
void trim_newline(char* line) {
    size_t len = strlen(line);
    if (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[len - 1] = '\0';
    }
}

// Проверяет, является ли строка комментарием или пустой
int is_ignored_line(const char* line) {
    const char* p = line;
    while (isspace((unsigned char)*p)) {
        p++;
    }
    return (*p == '\0' || (p[0] == '/' && p[1] == '/'));
}
int handle_size_from_line(GameState* state, const char* line) {
    int w, h;
    if (sscanf(line, "SIZE %d %d", &w, &h) != 2) {
        return 0;
    }
    if (w < 10 || w > 100 || h < 10 || h > 100) {
        return 0;
    }
    state->width = w;
    state->height = h;
    init_field(state);
    return 1;
}

int handle_start_from_line(GameState* state, const char* line) {
    int x, y;
    if (sscanf(line, "START %d %d", &x, &y) != 2) {
        return 0;
    }
    if (x < 0 || x >= state->width || y < 0 || y >= state->height) {
        return 0;
    }
    if (state->has_dino) {
        return 0;
    }
    state->dino_x = x;
    state->dino_y = y;
    state->field[y][x] = '#';
    state->has_dino = 1;
    return 1;
}

//Обработка команды MOVE
int handle_move_from_line(GameState* state, const char* line){
    //Проверка, что динозавр создан:
    if (!state->has_dino){
        fprintf(stderr, "Error: MOVE command without prior START\n");
        return 0;
    }

    char direction[10];
    if (sscanf(line, "MOVE %9s", direction) != 1) {
        fprintf(stderr, "Error: invalid MOVE command\n"); //некорректная 
        return 0;
    }

    // Сохраняем старую позицию
    int old_x = state->dino_x;
    int old_y = state->dino_y;

    // Определяем новую позицию
    int new_x = old_x;
    int new_y = old_y;

    if (strcmp(direction, "UP") == 0) {
        new_y = (old_y - 1 + state->height) % state->height;
    } else if (strcmp(direction, "DOWN") == 0) {
        new_y = (old_y + 1) % state->height;
    } else if (strcmp(direction, "LEFT") == 0) {
        new_x = (old_x - 1 + state->width) % state->width;
    } else if (strcmp(direction, "RIGHT") == 0) {
        new_x = (old_x + 1) % state->width;
    } else {
        fprintf(stderr, "Error: unknown direction in MOVE: %s\n", direction);
        return 0;
    }

    // Проверяем, что новая клетка не является ямой 
    if (state->field[new_y][new_x] == '%') {
        fprintf(stderr, "Error: the dinosaur stepped into a pit!\n");
        return 0; 
    }

    // Проверяем, что новая клетка не является горой 
    if (state->field[new_y][new_x] == '^') {
        fprintf(stderr, "Warning: the dinosaur cannot step on a mountain. The MOVE command is ignored.\n");
        return 1; 
    }
    
    // Проверяем, что новая клетка не является деревом 
    if (state->field[new_y][new_x] == '&') {
        fprintf(stderr, "Warning: the dinosaur cannot step on a tree. The MOVE command is ignored.\n");
        return 1; 
    }
    if (state->field[old_y][old_x] == '#'){
        state->field[old_y][old_x] = '_'; 
    }
    
    // Ставим динозавра на новую позицию
    state->dino_x = new_x;
    state->dino_y = new_y;
    state->field[new_y][new_x] = '#';

    return 1;
}

// Обработка команды PAINT
int handle_paint_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: PAINT command without prior START\n");
        return 0;
    }

    char color;
    if (sscanf(line, "PAINT %c", &color) != 1) {
        fprintf(stderr, "Error: invalid PAINT command\n");
        return 0;
    }

    // Проверяем, что цвет — строчная латинская буква 
    if (color < 'a' || color > 'z') {
        fprintf(stderr, "Error: color must be a lowercase Latin letter (a–z)\n");
        return 0;
    }

    // Окрашиваем клетку, где стоит динозавр
    state->field[state->dino_y][state->dino_x] = color;

    return 1;
}

// Обработка команды DIG
int handle_dig_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: DIG command without prior START\n");
        return 0;
    }

    char direction[10];
    if (sscanf(line, "DIG %9s", direction) != 1) {
        fprintf(stderr, "Error: invalid DIG command\n");
        return 0;
    }

    int dx = 0, dy = 0;

    if (strcmp(direction, "UP") == 0) {
        dy = -1;
    } else if (strcmp(direction, "DOWN") == 0) {
        dy = 1;
    } else if (strcmp(direction, "LEFT") == 0) {
        dx = -1;
    } else if (strcmp(direction, "RIGHT") == 0) {
        dx = 1;
    } else {
        fprintf(stderr, "Error: unknown direction in DIG: %s\n", direction);
        return 0;
    }

    // Вычисляем координаты соседней клетки с тороидальной топологией
    int target_x = (state->dino_x + dx + state->width) % state->width;
    int target_y = (state->dino_y + dy + state->height) % state->height;

    // Создаём яму 
    state->field[target_y][target_x] = '%';

    return 1;
}

// Обработка команды MOUND
int handle_mound_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: MOUND command without prior START\n");
        return 0;
    }

    char direction[10];
    if (sscanf(line, "MOUND %9s", direction) != 1) {
        fprintf(stderr, "Error: invalid MOUND command\n");
        return 0;
    }

    int dx = 0, dy = 0;

    if (strcmp(direction, "UP") == 0) {
        dy = -1;
    } else if (strcmp(direction, "DOWN") == 0) {
        dy = 1;
    } else if (strcmp(direction, "LEFT") == 0) {
        dx = -1;
    } else if (strcmp(direction, "RIGHT") == 0) {
        dx = 1;
    } else {
        fprintf(stderr, "Error: unknown direction in MOUND %s\n", direction);
        return 0;
    }

    int target_x = (state->dino_x + dx + state->width) % state->width;
    int target_y = (state->dino_y + dy + state->height) % state->height;

    // Если в клетке уже есть яма, то она засыпается
    if (state->field[target_y][target_x] == '%') {
        state->field[target_y][target_x] = '_';
    } else {
        // Иначе создаём гору
        state->field[target_y][target_x] = '^';
    }

    return 1;
}

// Обработка команды JUMP
int handle_jump_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: JUMP command without prior START\n");
        return 0;
    }

    char direction[10];
    int n;
    if (sscanf(line, "JUMP %9s %d", direction, &n) != 2) {
        fprintf(stderr, "Error: invalid JUMP command. Usage: JUMP <direction> <n>\n");
        return 0;
    }

    // Проверяем, что n > 0
    if (n <= 0) {
        fprintf(stderr, "Error: jump distance must be positive\n");
        return 0;
    }

    int dx = 0, dy = 0;

    if (strcmp(direction, "UP") == 0) {
        dy = -1;
    } else if (strcmp(direction, "DOWN") == 0) {
        dy = 1;
    } else if (strcmp(direction, "LEFT") == 0) {
        dx = -1;
    } else if (strcmp(direction, "RIGHT") == 0) {
        dx = 1;
    } else {
        fprintf(stderr, "Error: unknown direction in JUMP: %s\n", direction);
        return 0;
    }

    int new_x = (state->dino_x + dx * n + state->width) % state->width;
    int new_y = (state->dino_y + dy * n + state->height) % state->height;

    // Проверяем, что динозавр не приземляется на яму 
    if (state->field[new_y][new_x] == '%') {
        fprintf(stderr, "Error: the dinosaur landed on a pit during jump!\n");
        return 0; 
    }

    // Проверяем путь прыжка на наличие гор
    int current_x = state->dino_x;
    int current_y = state->dino_y;
    int stop_before_hill = 0;

    for (int step = 1; step <= n; step++) {
        int check_x = (current_x + dx * step + state->width) % state->width;
        int check_y = (current_y + dy * step + state->height) % state->height;

        // Если встречаем гору, останавливаемся перед ней
        if (state->field[check_y][check_x] == '^') {
            new_x = (current_x + dx * (step - 1) + state->width) % state->width;
            new_y = (current_y + dy * (step - 1) + state->height) % state->height;
            fprintf(stderr, "Warning: the dinosaur encountered a mountain at (%d, %d) and stopped before it.\n", check_x, check_y);
            stop_before_hill = 1;
            break;
        }
    }

    // Убираем динозавра со старой позиции
    state->field[state->dino_y][state->dino_x] = '_';

    // Ставим динозавра на новую позицию
    state->dino_x = new_x;
    state->dino_y = new_y;
    state->field[new_y][new_x] = '#';

    return 1;
}

// Обработка команды GROW
int handle_grow_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: GROW command without prior START\n");
        return 0;
    }

    char direction[10];
    if (sscanf(line, "GROW %9s", direction) != 1) {
        fprintf(stderr, "Error: invalid GROW command\n");
        return 0;
    }

    int dx = 0, dy = 0;

    if (strcmp(direction, "UP") == 0) {
        dy = -1;
    } else if (strcmp(direction, "DOWN") == 0) {
        dy = 1;
    } else if (strcmp(direction, "LEFT") == 0) {
        dx = -1;
    } else if (strcmp(direction, "RIGHT") == 0) {
        dx = 1;
    } else {
        fprintf(stderr, "Error: unknown direction in GROW: %s\n", direction);
        return 0;
    }

    int target_x = (state->dino_x + dx + state->width) % state->width;
    int target_y = (state->dino_y + dy + state->height) % state->height;


    if (state->field[target_y][target_x] != '%' && state->field[target_y][target_x] != '^'){
        state->field[target_y][target_x] = '&';
    }

    return 1;
}

// Обработка команды CUT
int handle_cut_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: CUT command without prior START\n");
        return 0;
    }

    char direction[10];
    if (sscanf(line, "CUT %9s", direction) != 1) {
        fprintf(stderr, "Error: invalid CUT command\n");
        return 0;
    }

    int dx = 0, dy = 0;

    if (strcmp(direction, "UP") == 0) {
        dy = -1;
    } else if (strcmp(direction, "DOWN") == 0) {
        dy = 1;
    } else if (strcmp(direction, "LEFT") == 0) {
        dx = -1;
    } else if (strcmp(direction, "RIGHT") == 0) {
        dx = 1;
    } else {
        fprintf(stderr, "Error: unknown direction in CUT: %s\n", direction);
        return 0;
    }

    // Вычисляем координаты соседней клетки с тороидальной топологией
    int target_x = (state->dino_x + dx + state->width) % state->width;
    int target_y = (state->dino_y + dy + state->height) % state->height;

    if (state->field[target_y][target_x] == '&'){
        state->field[target_y][target_x] = '_';
    }

    return 1;
}

// Обработка команды MAKE
int handle_make_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: MAKE command without prior START\n");
        return 0;
    }

    char direction[10];
    if (sscanf(line, "MAKE %9s", direction) != 1) {
        fprintf(stderr, "Error: invalid MAKE command\n");
        return 0;
    }

    int dx = 0, dy = 0;

    if (strcmp(direction, "UP") == 0) {
        dy = -1;
    } else if (strcmp(direction, "DOWN") == 0) {
        dy = 1;
    } else if (strcmp(direction, "LEFT") == 0) {
        dx = -1;
    } else if (strcmp(direction, "RIGHT") == 0) {
        dx = 1;
    } else {
        fprintf(stderr, "Error: unknown direction in MAKE: %s\n", direction);
        return 0;
    }

    // Вычисляем координаты соседней клетки с тороидальной топологией
    int target_x = (state->dino_x + dx + state->width) % state->width;
    int target_y = (state->dino_y + dy + state->height) % state->height;

    if (state->field[target_y][target_x] == '_'){
        state->field[target_y][target_x] = '@';
    }
    else{
        fprintf(stderr, "Warning: A stone can only be created on an empty cell. The СUT command is ignored.\n");
    }

    return 1;
}

// Обработка команды PUSH
int handle_push_from_line(GameState* state, const char* line) {
    if (!state->has_dino) {
        fprintf(stderr, "Error: PUSH command without prior START\n");
        return 0;
    }

    char direction[10];
    if (sscanf(line, "PUSH %9s", direction) != 1) {
        fprintf(stderr, "Error: invalid PUSH command\n");
        return 0;
    }

    int dx = 0, dy = 0;
    if (strcmp(direction, "UP") == 0) {
        dy = -1;
    } else if (strcmp(direction, "DOWN") == 0) {
        dy = 1;
    } else if (strcmp(direction, "LEFT") == 0) {
        dx = -1;
    } else if (strcmp(direction, "RIGHT") == 0) {
        dx = 1;
    } else {
        fprintf(stderr, "Error: unknown direction in PUSH: %s\n", direction);
        return 0;
    }

    // Позиция камня (соседняя клетка от динозавра)
    int stone_x = (state->dino_x + dx + state->width) % state->width;
    int stone_y = (state->dino_y + dy + state->height) % state->height;

    // Проверяем, что там именно камень
    if (state->field[stone_y][stone_x] != '@') {
        fprintf(stderr, "Error: no stone to push in direction %s\n", direction);
        return 0;
    }

    // Куда переместится камень 
    int next_x = (stone_x + dx + state->width) % state->width;
    int next_y = (stone_y + dy + state->height) % state->height;

    // Проверяем содержимое клетки
    char target_cell = state->field[next_y][next_x];

    if (target_cell == '%') {
        state->field[next_y][next_x] = '_';
        // Убираем камень с исходной позиции
        state->field[stone_y][stone_x] = '_';
    }
    else if (target_cell == '_' || 
             (target_cell >= 'a' && target_cell <= 'z')) {
        // Целевая клетка свободна (пустая или окрашенная)
        state->field[next_y][next_x] = '@';
        state->field[stone_y][stone_x] = '_';
    }
    else {
        // Встретил препятствие: гора, дерево, другой камень
        fprintf(stderr, "Warning: the stone collided with an obstacle. The PUSH command is ignored.\n");
        return 1; 
    }

    return 1;
}

// Основная функция
int main(int argc, char* argv[]) {
    Options opts = {1, 0, 0}; // По умолчанию: interval=1, no-display=off, no-save=off
    
    if (argc < 3) {
        fprintf(stderr, "Usage: %s input.txt output.txt [options]\n", argv[0]);
        fprintf(stderr, "Options:\n");
        fprintf(stderr, "  interval N    - set delay between updates (default 1 second)\n");
        fprintf(stderr, "  no-display    - disable console visualization\n");
        fprintf(stderr, "  no-save       - disable saving final state to output file\n");
    }

    char* input_filename = argv[1];
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "no-display") == 0) {
            opts.no_display = 1;
        } else if (strcmp(argv[i], "no-save") == 0) {
            opts.no_save = 1;
        } else if (strncmp(argv[i], "interval", 8) == 0) {
            char* endptr;
            long n = strtol(argv[i] + 9, &endptr, 10);
            if (*endptr == '\0' && n >= 0) {
                opts.interval = (int)n;
            } else {
                fprintf(stderr, "Error: invalid interval value\n");
                return 1;
            }
        } else {
            fprintf(stderr, "Error: unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    FILE* input = fopen(input_filename, "r");
    if (!input) {
        perror("Failed to open the input file");
        return 1;
    }

    GameState state = {0};
    char line[256];
    int got_size = 0;
    int got_start = 0;

    while (fgets(line, sizeof(line), input)) {
        trim_newline(line);

        // Проверка: запрещены левые пробелы и табы
        if (line[0] == ' ' || line[0] == '\t') {
            fprintf(stderr, "Error: invalid indent in line: \"%s\"\n", line); //недопустимый отступ
            fclose(input);
            return 1;
        }

        // Пропускаем комментарии и пустые строки
        if (is_ignored_line(line)) {
            continue;
        }

        // Обработка SIZE
        if (!got_size) {
            if (strncmp(line, "SIZE ", 5) == 0) {
                if (!handle_size_from_line(&state, line)) {
                    
                    fprintf(stderr, "Command error SIZE\n");
                    fclose(input);
                    return 1;
                }
                got_size = 1;
            } else {
                
                fprintf(stderr, "Error: the first command must be SIZE\n");
                fclose(input);
                return 1;
            }
        }
        // Обработка START
        else if (!got_start) {
            if (strncmp(line, "START ", 6) == 0) {
                if (!handle_start_from_line(&state, line)) {
                    fprintf(stderr, "Command error START\n");
                    fclose(input);
                    return 1;
                }
                got_start = 1;
            } else {
                fprintf(stderr, "Error: SIZE must be followed by START\n");
                fclose(input);
                return 1;
            }
        }
 
        // обработка остальных команд
        else {
            if (strncmp(line, "MOVE ", 5) == 0) {
                if (!handle_move_from_line(&state, line)) {
                    fprintf(stderr, "Command error MOVE\n");
                    fclose(input);
                    return 1;
                }
            
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }
            else if (strncmp(line, "PAINT ", 6) == 0) {
                if (!handle_paint_from_line(&state, line)) {
                    fprintf(stderr, "Error in command PAINT\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }
            else if (strncmp(line, "DIG ", 4) == 0) {
                if (!handle_dig_from_line(&state, line)) {
                    fprintf(stderr, "Error in command DIG\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }
            else if (strncmp(line, "MOUND ", 6) == 0) {
                if (!handle_mound_from_line(&state, line)) {
                    fprintf(stderr, "Error in command MOUND\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }
            else if (strncmp(line, "JUMP ", 5) == 0) {
                if (!handle_jump_from_line(&state, line)) {
                    fprintf(stderr, "Error in command JUMP\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }
            else if (strncmp(line, "GROW ", 5) == 0) {
                if (!handle_grow_from_line(&state, line)) {
                    fprintf(stderr, "Error in command GROW\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }
            else if (strncmp(line, "CUT ", 4) == 0) {
                if (!handle_cut_from_line(&state, line)) {
                    fprintf(stderr, "Error in command CUT\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }
            else if (strncmp(line, "MAKE ", 5) == 0) {
                if (!handle_make_from_line(&state, line)) {
                    fprintf(stderr, "Error in command MAKE\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }

            else if (strncmp(line, "PUSH ", 5) == 0) {
                if (!handle_push_from_line(&state, line)) {
                    fprintf(stderr, "Error in command PUSH\n");
                    fclose(input);
                    return 1;
                }
                if (!opts.no_display) {
                    clear_console();
                    print_field(&state);
                    delay_seconds(opts.interval);
                }
            }

            else {
                // Неизвестная команда
                fprintf(stderr, "Error: unknown command: %s\n", line);
                fclose(input);
                return 1;
            }
        }
    }

    fclose(input);

    if (!got_size) {
        fprintf(stderr, "Error: missing command SIZE\n");
        return 1;
    }
    if (!got_start) {
        fprintf(stderr, "Error: missing command START\n");
        return 1;
    }

    if (!opts.no_display) {
        clear_console();
        print_field(&state);
        delay_seconds(opts.interval);
    }
    printf("Field created: %dx%d\n", state.width, state.height);//поле создано
    printf("The dinosaur on: (%d, %d)\n", state.dino_x, state.dino_y);//динозавр на

    if (!opts.no_save) {
        FILE* output = fopen(argv[2], "w");
        if (!output) {
            perror("Failed to open output file");
            return 1;
        }
        for (int y = 0; y < state.height; y++) {
            for (int x = 0; x < state.width; x++) {
                fputc(state.field[y][x], output);
            }
            fputc('\n', output);
        }
        fclose(output);
    }
    return 0;
}