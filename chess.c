#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/*
 * Chess game on an 8x10 board (8 rows, 10 columns A-J).
 * New piece: Anteater (A/a) - moves like a king, can only capture pawns,
 * and chain-eats adjacent pawns in one move.
 *
 * Piece encoding (uppercase = white, lowercase = black):
 *   K/k = King, Q/q = Queen, R/r = Rook, N/n = Knight,
 *   B/b = Bishop, P/p = Pawn (ant), A/a = Anteater (not used for piece -
 *   we use 'E/e' for antEater to avoid clash with file 'a')
 *
 * Actually let's use: T/t = anTeater to avoid all ambiguity.
 */

#define ROWS 8
#define COLS 10

/* Piece characters: uppercase white, lowercase black, '.' empty */
#define EMPTY '.'

#define IS_WHITE(p) ((p) >= 'A' && (p) <= 'Z')
#define IS_BLACK(p) ((p) >= 'a' && (p) <= 'z')
#define IS_PIECE(p) (IS_WHITE(p) || IS_BLACK(p))
#define SAME_SIDE(a, b) ((IS_WHITE(a) && IS_WHITE(b)) || (IS_BLACK(a) && IS_BLACK(b)))
#define OTHER_SIDE(a, b) ((IS_WHITE(a) && IS_BLACK(b)) || (IS_BLACK(a) && IS_WHITE(b)))

#define TO_UPPER(p) (((p) >= 'a' && (p) <= 'z') ? ((p) - 32) : (p))

char board[ROWS][COLS];
int current_player; /* 0 = white, 1 = black */
int game_over;

/* Track king positions for check detection */
int white_king_r, white_king_c;
int black_king_r, black_king_c;

void init_board(void) {
    /* Row 0 = rank 1 (white back rank), Row 7 = rank 8 (black back rank) */
    /* Columns: A=0, B=1, C=2, D=3, E=4, F=5, G=6, H=7, I=8, J=9 */

    /* Clear board */
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            board[r][c] = EMPTY;

    /* White back rank (row 0): R N B T Q K T B N R */
    board[0][0] = 'R'; board[0][1] = 'N'; board[0][2] = 'B';
    board[0][3] = 'T'; board[0][4] = 'Q'; board[0][5] = 'K';
    board[0][6] = 'T'; board[0][7] = 'B'; board[0][8] = 'N';
    board[0][9] = 'R';

    /* White pawns (row 1) */
    for (int c = 0; c < COLS; c++)
        board[1][c] = 'P';

    /* Black pawns (row 6) */
    for (int c = 0; c < COLS; c++)
        board[6][c] = 'p';

    /* Black back rank (row 7): r n b t q k t b n r */
    board[7][0] = 'r'; board[7][1] = 'n'; board[7][2] = 'b';
    board[7][3] = 't'; board[7][4] = 'q'; board[7][5] = 'k';
    board[7][6] = 't'; board[7][7] = 'b'; board[7][8] = 'n';
    board[7][9] = 'r';

    white_king_r = 0; white_king_c = 5;
    black_king_r = 7; black_king_c = 5;

    current_player = 0; /* white starts */
    game_over = 0;
}

void print_board(void) {
    printf("\n");
    for (int r = ROWS - 1; r >= 0; r--) {
        printf("  %d  ", r + 1);
        for (int c = 0; c < COLS; c++) {
            printf(" %c", board[r][c]);
        }
        printf("\n");
    }
    printf("\n     ");
    for (int c = 0; c < COLS; c++)
        printf(" %c", 'A' + c);
    printf("\n\n");
}

int in_bounds(int r, int c) {
    return r >= 0 && r < ROWS && c >= 0 && c < COLS;
}

/*
 * Check if a square (r, c) is attacked by any piece of the given color.
 * color: 0 = white attacking, 1 = black attacking.
 * Note: Anteaters do NOT threaten the king, so we exclude them.
 */
int is_square_attacked(int r, int c, int by_color) {
    /* Check attacks by pawns */
    if (by_color == 0) { /* white pawns attack diagonally upward */
        if (in_bounds(r - 1, c - 1) && board[r - 1][c - 1] == 'P') return 1;
        if (in_bounds(r - 1, c + 1) && board[r - 1][c + 1] == 'P') return 1;
    } else { /* black pawns attack diagonally downward */
        if (in_bounds(r + 1, c - 1) && board[r + 1][c - 1] == 'p') return 1;
        if (in_bounds(r + 1, c + 1) && board[r + 1][c + 1] == 'p') return 1;
    }

    /* Check attacks by knights */
    int knight_moves[8][2] = {
        {-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}
    };
    char kn = (by_color == 0) ? 'N' : 'n';
    for (int i = 0; i < 8; i++) {
        int nr = r + knight_moves[i][0], nc = c + knight_moves[i][1];
        if (in_bounds(nr, nc) && board[nr][nc] == kn) return 1;
    }

    /* Check attacks by king */
    char ki = (by_color == 0) ? 'K' : 'k';
    for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0) continue;
            int nr = r + dr, nc = c + dc;
            if (in_bounds(nr, nc) && board[nr][nc] == ki) return 1;
        }

    /* Note: Anteater (T/t) does NOT threaten the king - intentionally excluded */

    /* Check attacks by rook/queen (straight lines) */
    char rk = (by_color == 0) ? 'R' : 'r';
    char qu = (by_color == 0) ? 'Q' : 'q';
    int dirs_straight[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (int d = 0; d < 4; d++) {
        for (int step = 1; ; step++) {
            int nr = r + dirs_straight[d][0] * step;
            int nc = c + dirs_straight[d][1] * step;
            if (!in_bounds(nr, nc)) break;
            if (board[nr][nc] != EMPTY) {
                if (board[nr][nc] == rk || board[nr][nc] == qu) return 1;
                break;
            }
        }
    }

    /* Check attacks by bishop/queen (diagonals) */
    char bi = (by_color == 0) ? 'B' : 'b';
    int dirs_diag[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
    for (int d = 0; d < 4; d++) {
        for (int step = 1; ; step++) {
            int nr = r + dirs_diag[d][0] * step;
            int nc = c + dirs_diag[d][1] * step;
            if (!in_bounds(nr, nc)) break;
            if (board[nr][nc] != EMPTY) {
                if (board[nr][nc] == bi || board[nr][nc] == qu) return 1;
                break;
            }
        }
    }

    return 0;
}

/* Check if the given player's king is in check */
int is_in_check(int player) {
    int kr, kc;
    if (player == 0) { kr = white_king_r; kc = white_king_c; }
    else { kr = black_king_r; kc = black_king_c; }
    return is_square_attacked(kr, kc, 1 - player);
}

/*
 * Validate and execute a move. Returns 1 if valid, 0 if invalid.
 * fr, fc = from row/col; tr, tc = to row/col.
 * If 'dry_run' is set, we test legality but don't permanently apply.
 */
int try_move(int fr, int fc, int tr, int tc, int dry_run);

/* Chain-eat: after anteater lands on a pawn, recursively eat adjacent pawns */
void anteater_chain_eat(int r, int c, int enemy_pawn) {
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0) continue;
            int nr = r + dr, nc = c + dc;
            if (in_bounds(nr, nc) && board[nr][nc] == enemy_pawn) {
                board[nr][nc] = EMPTY;
                anteater_chain_eat(nr, nc, enemy_pawn);
            }
        }
    }
}

/*
 * Check if a piece can make a given move (basic movement rules).
 * Does NOT check for leaving own king in check (that's done in try_move).
 */
int is_valid_piece_move(int fr, int fc, int tr, int tc) {
    char piece = board[fr][fc];
    char target = board[tr][tc];
    char upper = TO_UPPER(piece);
    int dr = tr - fr, dc = tc - fc;
    int adr = abs(dr), adc = abs(dc);

    /* Can't capture own piece */
    if (IS_PIECE(target) && SAME_SIDE(piece, target)) return 0;

    switch (upper) {
    case 'P': { /* Pawn */
        int dir = IS_WHITE(piece) ? 1 : -1;
        int start_row = IS_WHITE(piece) ? 1 : 6;

        if (dc == 0 && target == EMPTY) {
            /* Single push */
            if (dr == dir) return 1;
            /* Double push from start */
            if (dr == 2 * dir && fr == start_row &&
                board[fr + dir][fc] == EMPTY) return 1;
        }
        /* Capture diagonally */
        if (dr == dir && adc == 1 && IS_PIECE(target) && OTHER_SIDE(piece, target))
            return 1;
        return 0;
    }
    case 'R': /* Rook */
        if (dr != 0 && dc != 0) return 0;
        { /* Check path is clear */
            int step_r = (dr == 0) ? 0 : (dr > 0 ? 1 : -1);
            int step_c = (dc == 0) ? 0 : (dc > 0 ? 1 : -1);
            int cr = fr + step_r, cc = fc + step_c;
            while (cr != tr || cc != tc) {
                if (board[cr][cc] != EMPTY) return 0;
                cr += step_r; cc += step_c;
            }
        }
        /* Can't capture friendly */
        if (IS_PIECE(target) && SAME_SIDE(piece, target)) return 0;
        return 1;

    case 'N': /* Knight */
        if ((adr == 2 && adc == 1) || (adr == 1 && adc == 2)) return 1;
        return 0;

    case 'B': /* Bishop */
        if (adr != adc || adr == 0) return 0;
        {
            int step_r = dr > 0 ? 1 : -1;
            int step_c = dc > 0 ? 1 : -1;
            int cr = fr + step_r, cc = fc + step_c;
            while (cr != tr || cc != tc) {
                if (board[cr][cc] != EMPTY) return 0;
                cr += step_r; cc += step_c;
            }
        }
        return 1;

    case 'Q': /* Queen */
        if (dr == 0 || dc == 0 || adr == adc) {
            int step_r = (dr == 0) ? 0 : (dr > 0 ? 1 : -1);
            int step_c = (dc == 0) ? 0 : (dc > 0 ? 1 : -1);
            int cr = fr + step_r, cc = fc + step_c;
            while (cr != tr || cc != tc) {
                if (board[cr][cc] != EMPTY) return 0;
                cr += step_r; cc += step_c;
            }
            return 1;
        }
        return 0;

    case 'K': /* King */
        if (adr <= 1 && adc <= 1 && (adr + adc > 0)) return 1;
        return 0;

    case 'T': { /* Anteater */
        /* Moves one step in any direction (like a king) */
        if (adr > 1 || adc > 1 || (adr + adc == 0)) return 0;
        /* Can only capture enemy pawns, nothing else */
        if (IS_PIECE(target)) {
            char enemy_pawn = IS_WHITE(piece) ? 'p' : 'P';
            if (target != enemy_pawn) return 0;
        }
        return 1;
    }
    }
    return 0;
}

/*
 * Try a move. Validates piece movement, checks that own king isn't left in check.
 * If dry_run == 0, the move is applied permanently (with chain eating for anteater).
 * Returns 1 on success.
 */
int try_move(int fr, int fc, int tr, int tc, int dry_run) {
    char piece = board[fr][fc];
    char target = board[tr][tc];

    if (!is_valid_piece_move(fr, fc, tr, tc)) return 0;

    /* Temporarily apply move */
    board[tr][tc] = piece;
    board[fr][fc] = EMPTY;

    /* Update king position if king moved */
    int old_wkr = white_king_r, old_wkc = white_king_c;
    int old_bkr = black_king_r, old_bkc = black_king_c;
    if (piece == 'K') { white_king_r = tr; white_king_c = tc; }
    if (piece == 'k') { black_king_r = tr; black_king_c = tc; }

    int player = IS_WHITE(piece) ? 0 : 1;
    int in_check = is_in_check(player);

    if (in_check || dry_run) {
        /* Undo move */
        board[fr][fc] = piece;
        board[tr][tc] = target;
        white_king_r = old_wkr; white_king_c = old_wkc;
        black_king_r = old_bkr; black_king_c = old_bkc;
        if (in_check) return 0;
        return 1; /* dry_run: legal move */
    }

    /* Move is applied permanently */

    /* Anteater chain eating */
    if (TO_UPPER(piece) == 'T' && IS_PIECE(target)) {
        char enemy_pawn = IS_WHITE(piece) ? 'p' : 'P';
        anteater_chain_eat(tr, tc, enemy_pawn);
    }

    /* Pawn promotion: promote to queen on last rank */
    if (piece == 'P' && tr == ROWS - 1) {
        printf("Pawn promoted to Queen!\n");
        board[tr][tc] = 'Q';
    }
    if (piece == 'p' && tr == 0) {
        printf("Pawn promoted to Queen!\n");
        board[tr][tc] = 'q';
    }

    return 1;
}

/*
 * Check if a player has any legal moves.
 */
int has_legal_moves(int player) {
    for (int fr = 0; fr < ROWS; fr++)
        for (int fc = 0; fc < COLS; fc++) {
            char p = board[fr][fc];
            if (!IS_PIECE(p)) continue;
            if ((player == 0 && !IS_WHITE(p)) || (player == 1 && !IS_BLACK(p)))
                continue;
            for (int tr = 0; tr < ROWS; tr++)
                for (int tc = 0; tc < COLS; tc++) {
                    if (fr == tr && fc == tc) continue;
                    if (try_move(fr, fc, tr, tc, 1))
                        return 1;
                }
        }
    return 0;
}

int parse_square(const char *s, int *r, int *c) {
    if (strlen(s) < 2) return 0;
    char col_ch = toupper(s[0]);
    if (col_ch < 'A' || col_ch > 'J') return 0;
    *c = col_ch - 'A';
    char row_ch = s[1];
    if (row_ch < '1' || row_ch > '8') return 0;
    *r = row_ch - '1';
    return 1;
}

int main(void) {
    init_board();

    printf("=== Chess 8x10 with Anteaters ===\n");
    printf("Columns A-J, Rows 1-8\n");
    printf("Pieces: K=King Q=Queen R=Rook B=Bishop N=Knight P=Pawn T=Anteater\n");
    printf("  Uppercase=White, lowercase=Black\n");
    printf("Enter moves as: E2 E4  (from-square to-square)\n");
    printf("Type 'quit' to exit.\n");

    while (!game_over) {
        print_board();

        /* Check for checkmate / stalemate */
        if (!has_legal_moves(current_player)) {
            if (is_in_check(current_player)) {
                printf("%s is in checkmate! %s wins!\n",
                       current_player == 0 ? "White" : "Black",
                       current_player == 0 ? "Black" : "White");
            } else {
                printf("Stalemate! It's a draw.\n");
            }
            game_over = 1;
            break;
        }

        if (is_in_check(current_player))
            printf("%s is in CHECK!\n", current_player == 0 ? "White" : "Black");

        printf("%s's turn: ", current_player == 0 ? "White" : "Black");
        fflush(stdout);

        char input[64];
        if (!fgets(input, sizeof(input), stdin)) break;

        /* Remove trailing newline */
        input[strcspn(input, "\n")] = '\0';

        if (strcmp(input, "quit") == 0 || strcmp(input, "exit") == 0) {
            printf("Game ended.\n");
            break;
        }

        /* Parse input: "E2 E4" */
        char from_str[4], to_str[4];
        if (sscanf(input, "%3s %3s", from_str, to_str) != 2) {
            printf("Invalid input. Use format: E2 E4\n");
            continue;
        }

        int fr, fc, tr, tc;
        if (!parse_square(from_str, &fr, &fc) || !parse_square(to_str, &tr, &tc)) {
            printf("Invalid square. Columns A-J, Rows 1-8.\n");
            continue;
        }

        char piece = board[fr][fc];
        if (piece == EMPTY) {
            printf("No piece at %s.\n", from_str);
            continue;
        }

        if ((current_player == 0 && !IS_WHITE(piece)) ||
            (current_player == 1 && !IS_BLACK(piece))) {
            printf("That's not your piece!\n");
            continue;
        }

        if (!try_move(fr, fc, tr, tc, 0)) {
            printf("Illegal move.\n");
            continue;
        }

        printf("%s moves %c from %s to %s\n",
               current_player == 0 ? "White" : "Black",
               piece, from_str, to_str);

        current_player = 1 - current_player;
    }

    return 0;
}
