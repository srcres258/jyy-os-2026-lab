#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <stdbool.h>
#include <errno.h>

#define MAX_ROWS 100
#define MAX_COLS 100
#define MAX_PLAYERS 10

typedef struct {
    char grid[MAX_ROWS][MAX_COLS];
    int rows;
    int cols;
    int player_positions[MAX_PLAYERS][2]; // [row, col] for each player ID
} Map;

// Function prototypes
void print_usage(const char *program_name);
void print_version(void);
int load_map(const char *filename, Map *map);
bool check_connectivity(Map *map);
bool is_valid_move(Map *map, int player_id, const char *direction);
bool make_move(Map *map, int player_id, const char *direction);
int find_first_empty(Map *map, int *row, int *col);
void print_map(Map *map);

int main(int argc, char *argv[]) {
    char *map_file = NULL;
    int player_id = -1;
    char *move_direction = NULL;
    bool show_version = false;
    
    static struct option long_options[] = {
        {"map", required_argument, 0, 'm'},
        {"player", required_argument, 0, 'p'},
        {"move", required_argument, 0, 0},
        {"version", no_argument, 0, 'v'},
        {0, 0, 0, 0}
    };
    
    int opt;
    int option_index = 0;
    
    while ((opt = getopt_long(argc, argv, "m:p:v", long_options, &option_index)) != -1) {
        switch (opt) {
            case 'm':
                map_file = optarg;
                break;
            case 'p':
                player_id = atoi(optarg);
                break;
            case 'v':
                show_version = true;
                break;
            case 0:
                // Long option without short equivalent
                if (strcmp(long_options[option_index].name, "move") == 0) {
                    move_direction = optarg;
                } else if (strcmp(long_options[option_index].name, "version") == 0) {
                    show_version = true;
                }
                break;
            default:
                print_usage(argv[0]);
                return EXIT_FAILURE;
        }
    }
    
    // Handle --version
    if (show_version) {
        if (argc > 2) {
            // --version with other arguments is an error
            return EXIT_FAILURE;
        }
        print_version();
        return EXIT_SUCCESS;
    }
    
    // Check required arguments for non-version commands
    if (map_file == NULL || player_id == -1) {
        fprintf(stderr, "Error: Missing required arguments\n");
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    
    // Validate player ID
    if (player_id < 0 || player_id > 9) {
        fprintf(stderr, "Error: Invalid player ID (must be 0-9)\n");
        return EXIT_FAILURE;
    }
    
    // Load map
    Map map;
    if (load_map(map_file, &map) != 0) {
        fprintf(stderr, "Error: Failed to load map\n");
        return EXIT_FAILURE;
    }
    
    // Check connectivity
    if (!check_connectivity(&map)) {
        fprintf(stderr, "Error: Map is not fully connected\n");
        return EXIT_FAILURE;
    }
    
    // Handle movement if specified
    if (move_direction != NULL) {
        if (!is_valid_move(&map, player_id, move_direction)) {
            fprintf(stderr, "Error: Invalid move\n");
            return EXIT_FAILURE;
        }
        
        if (!make_move(&map, player_id, move_direction)) {
            fprintf(stderr, "Error: Move failed\n");
            return EXIT_FAILURE;
        }
        
        // Save the updated map back to file
        FILE *f = fopen(map_file, "w");
        if (f == NULL) {
            fprintf(stderr, "Error: Cannot write map file\n");
            return EXIT_FAILURE;
        }
        
        for (int i = 0; i < map.rows; i++) {
            fprintf(f, "%s\n", map.grid[i]);
        }
        fclose(f);
    } else {
        // Just print the map
        print_map(&map);
    }
    
    return EXIT_SUCCESS;
}

void print_usage(const char *program_name) {
    printf("Usage: %s [-m|--map FILE] [-p|--player ID] [--move DIRECTION] [--version]\n", program_name);
    printf("  -m, --map FILE      Specify map file path\n");
    printf("  -p, --player ID     Specify player ID (0-9)\n");
    printf("  --move DIRECTION    Move player (up, down, left, right)\n");
    printf("  --version           Show version information\n");
}

void print_version(void) {
    printf("Labyrinth Game version 1.0\n");
}

int load_map(const char *filename, Map *map) {
    FILE *f = fopen(filename, "r");
    if (f == NULL) {
        return -1;
    }
    
    char line[MAX_COLS + 2]; // +2 for newline and null terminator
    int row = 0;
    int expected_cols = -1;
    
    // Initialize player positions to -1 (not found)
    for (int i = 0; i < MAX_PLAYERS; i++) {
        map->player_positions[i][0] = -1;
        map->player_positions[i][1] = -1;
    }
    
    while (fgets(line, sizeof(line), f) != NULL && row < MAX_ROWS) {
        // Remove newline
        line[strcspn(line, "\n")] = 0;
        
        int cols = strlen(line);
        
        // Check if all rows have same length
        if (expected_cols == -1) {
            expected_cols = cols;
        } else if (cols != expected_cols) {
            fclose(f);
            return -1;
        }
        
        // Check for valid characters and record player positions
        for (int i = 0; i < cols; i++) {
            char c = line[i];
            if (c != '#' && c != '.' && (c < '0' || c > '9')) {
                fclose(f);
                return -1;
            }
            
            if (c >= '0' && c <= '9') {
                int pid = c - '0';
                if (map->player_positions[pid][0] != -1) {
                    // Player already found, duplicate player ID
                    fclose(f);
                    return -1;
                }
                map->player_positions[pid][0] = row;
                map->player_positions[pid][1] = i;
            }
        }
        
        strcpy(map->grid[row], line);
        row++;
    }
    
    fclose(f);
    
    if (row == 0) {
        return -1;
    }
    
    map->rows = row;
    map->cols = expected_cols;
    
    // Check size limits
    if (map->rows > MAX_ROWS || map->cols > MAX_COLS) {
        return -1;
    }
    
    return 0;
}

bool check_connectivity(Map *map) {
    bool visited[MAX_ROWS][MAX_COLS] = {false};
    int stack[MAX_ROWS * MAX_COLS][2];
    int stack_top = 0;
    
    // Find first empty cell or player cell
    int start_row = -1, start_col = -1;
    for (int i = 0; i < map->rows && start_row == -1; i++) {
        for (int j = 0; j < map->cols && start_row == -1; j++) {
            if (map->grid[i][j] != '#') {
                start_row = i;
                start_col = j;
            }
        }
    }
    
    if (start_row == -1) {
        // No empty cells, consider connected
        return true;
    }
    
    // DFS from first empty cell
    stack[stack_top][0] = start_row;
    stack[stack_top][1] = start_col;
    stack_top++;
    visited[start_row][start_col] = true;
    
    int directions[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    
    while (stack_top > 0) {
        stack_top--;
        int r = stack[stack_top][0];
        int c = stack[stack_top][1];
        
        for (int d = 0; d < 4; d++) {
            int nr = r + directions[d][0];
            int nc = c + directions[d][1];
            
            if (nr >= 0 && nr < map->rows && nc >= 0 && nc < map->cols &&
                !visited[nr][nc] && map->grid[nr][nc] != '#') {
                visited[nr][nc] = true;
                stack[stack_top][0] = nr;
                stack[stack_top][1] = nc;
                stack_top++;
            }
        }
    }
    
    // Check if all non-wall cells are visited
    for (int i = 0; i < map->rows; i++) {
        for (int j = 0; j < map->cols; j++) {
            if (map->grid[i][j] != '#' && !visited[i][j]) {
                return false;
            }
        }
    }
    
    return true;
}

bool is_valid_move(Map *map, int player_id, const char *direction) {
    int r = map->player_positions[player_id][0];
    int c = map->player_positions[player_id][1];
    
    // Player not found in map, will be placed at first empty cell
    if (r == -1) {
        // Check if there is at least one empty cell
        int dummy_r, dummy_c;
        return find_first_empty(map, &dummy_r, &dummy_c) != 0;
    }
    
    int dr = 0, dc = 0;
    if (strcmp(direction, "up") == 0) {
        dr = -1;
    } else if (strcmp(direction, "down") == 0) {
        dr = 1;
    } else if (strcmp(direction, "left") == 0) {
        dc = -1;
    } else if (strcmp(direction, "right") == 0) {
        dc = 1;
    } else {
        return false;
    }
    
    int nr = r + dr;
    int nc = c + dc;
    
    // Check bounds
    if (nr < 0 || nr >= map->rows || nc < 0 || nc >= map->cols) {
        return false;
    }
    
    // Check if target is empty (not wall and not another player)
    if (map->grid[nr][nc] == '#') {
        return false;
    }
    
    // Check if target has another player
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (i != player_id && map->player_positions[i][0] == nr && map->player_positions[i][1] == nc) {
            return false;
        }
    }
    
    return true;
}

bool make_move(Map *map, int player_id, const char *direction) {
    int r = map->player_positions[player_id][0];
    int c = map->player_positions[player_id][1];
    
    // Player not found, place at first empty cell
    if (r == -1) {
        int new_r, new_c;
        if (!find_first_empty(map, &new_r, &new_c)) {
            return false;
        }
        
        // Place player
        map->grid[new_r][new_c] = '0' + player_id;
        map->player_positions[player_id][0] = new_r;
        map->player_positions[player_id][1] = new_c;
        return true;
    }
    
    int dr = 0, dc = 0;
    if (strcmp(direction, "up") == 0) {
        dr = -1;
    } else if (strcmp(direction, "down") == 0) {
        dr = 1;
    } else if (strcmp(direction, "left") == 0) {
        dc = -1;
    } else if (strcmp(direction, "right") == 0) {
        dc = 1;
    } else {
        return false;
    }
    
    int nr = r + dr;
    int nc = c + dc;
    
    // Update grid
    map->grid[r][c] = '.';  // Old position becomes empty
    map->grid[nr][nc] = '0' + player_id;  // New position has player
    
    // Update player position
    map->player_positions[player_id][0] = nr;
    map->player_positions[player_id][1] = nc;
    
    return true;
}

int find_first_empty(Map *map, int *row, int *col) {
    for (int i = 0; i < map->rows; i++) {
        for (int j = 0; j < map->cols; j++) {
            if (map->grid[i][j] == '.') {
                *row = i;
                *col = j;
                return 1;
            }
        }
    }
    return 0;
}

void print_map(Map *map) {
    for (int i = 0; i < map->rows; i++) {
        printf("%s\n", map->grid[i]);
    }
}