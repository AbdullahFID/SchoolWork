#include "board.h"
#include "panic.h"
#include <stdio.h>   // for printf

// -------------------------
// Simple string helpers
// -------------------------

const char *player_string(enum chess_player player)
{
    switch (player)
    {
    case PLAYER_WHITE:
        return "white";
    case PLAYER_BLACK:
        return "black";
    }
    return "unknown";
}

const char *piece_string(enum chess_piece piece)
{
    switch (piece)
    {
    case PIECE_PAWN:
        return "pawn";
    case PIECE_KNIGHT:
        return "knight";
    case PIECE_BISHOP:
        return "bishop";
    case PIECE_ROOK:
        return "rook";
    case PIECE_QUEEN:
        return "queen";
    case PIECE_KING:
        return "king";
    default:
        return "empty";
    }
}

// -------------------------
// Internal helper functions
// -------------------------

// Check if (rank, file) is on the board.
static bool is_inside_board(int rank, int file)
{
    return rank >= 0 && rank < 8 && file >= 0 && file < 8;
}

// Check if a square is empty.
static bool is_empty(const struct chess_board *board, int rank, int file)
{
    return is_inside_board(rank, file) &&
           board->sq[rank][file].type ==PIECE_EMPTY;
}

// Check if a square holds an opponent piece.
static bool is_opponent_piece(const struct chess_board *board,
                              int rank, int file,
                              enum chess_player player)
{
    if (!is_inside_board(rank, file))
        return false;

    if (board->sq[rank][file].type ==PIECE_EMPTY)
        return false;

    return board->sq[rank][file].owner != player;
}

// Place a single piece on the board.
static void place_piece(struct chess_board *board,
                        int rank, int file,
                        enum chess_piece type,
                        enum chess_player owner)
{
    board->sq[rank][file].type = type;
    board->sq[rank][file].owner = owner;
}

// Check if the straight path (rank or file) between from and to is clear.
static bool is_clear_straight(const struct chess_board *board,
                              int from_rank, int from_file,
                              int to_rank, int to_file)
{
    if (from_rank ==to_rank)
    {
        int step = (to_file > from_file) ? 1 : -1;
        for (int f = from_file + step; f != to_file; f += step)
        {
            if (board->sq[from_rank][f].type != PIECE_EMPTY)
                return false;
        }
        return true;
    }
    else if (from_file ==to_file)
    {
        int step = (to_rank > from_rank) ? 1 : -1;
        for (int r = from_rank + step; r != to_rank; r += step)
        {
            if (board->sq[r][from_file].type != PIECE_EMPTY)
                return false;
        }
        return true;
    }
    return false;
}

// Check if the diagonal path between from and to is clear.
static bool is_clear_diagonal(const struct chess_board *board,
                              int from_rank, int from_file,
                              int to_rank, int to_file)
{
    int dr = to_rank - from_rank;
    int df = to_file - from_file;

    if (dr ==0 || df ==0)
        return false;

    if (dr > 0 && df > 0 && dr ==df)
    {
        // Down-right
        for (int r = from_rank + 1, f = from_file + 1; r != to_rank; r++, f++)
        {
            if (board->sq[r][f].type != PIECE_EMPTY)
                return false;
        }
        return true;
    }
    if (dr > 0 && df < 0 && dr ==-df)
    {
        // Down-left
        for (int r = from_rank + 1, f = from_file - 1; r != to_rank; r++, f--)
        {
            if (board->sq[r][f].type != PIECE_EMPTY)
                return false;
        }
        return true;
    }
    if (dr < 0 && df > 0 && -dr ==df)
    {
        // Up-right
        for (int r = from_rank - 1, f = from_file + 1; r != to_rank; r--, f++)
        {
            if (board->sq[r][f].type != PIECE_EMPTY)
                return false;
        }
        return true;
    }
    if (dr < 0 && df < 0 && dr ==df)
    {
        // Up-left
        for (int r = from_rank - 1, f = from_file - 1; r != to_rank; r--, f--)
        {
            if (board->sq[r][f].type != PIECE_EMPTY)
                return false;
        }
        return true;
    }

    return false;
}

// Can a given piece at (from_rank, from_file) reach move->to_rank/to_file
// with the basic movement rules and occupancy constraints?
// This ignores "check" (own king safety); that is handled later.
static bool can_piece_reach_for_move(const struct chess_board *board,
                                     const struct chess_move *move,
                                     int from_rank, int from_file,
                                     enum chess_player player)
{
    int to_rank = move->to_rank;
    int to_file = move->to_file;

    if (!is_inside_board(from_rank, from_file) ||
        !is_inside_board(to_rank, to_file))
        return false;

    if (from_rank ==to_rank && from_file ==to_file)
        return false;

    enum chess_piece type = move->piece_type;

    // Check occupancy rules at destination.
    enum chess_piece dest_type = board->sq[to_rank][to_file].type;
    enum chess_player dest_owner = board->sq[to_rank][to_file].owner;

    if (move->is_capture)
    {
        // A capture requires either an opponent piece in the destination
        // or (for pawns) a possible en passant capture.
        if (type != PIECE_PAWN)
        {
            // Non-pawn capture: must hit opponent piece.
            if (dest_type ==PIECE_EMPTY || dest_owner ==player)
                return false;
        }
        // For pawns, we will also allow en passant capture where dest is empty.
        // That logic appears below.
    }
    else
    {
        // Non-capture: destination must be empty.
        if (dest_type != PIECE_EMPTY)
            return false;
    }

    int dr = to_rank - from_rank;
    int df = to_file - from_file;

    switch (type)
    {
    case PIECE_PAWN:
    {
        int dir = (player ==PLAYER_WHITE) ? 1 : -1;

        // Pawn capture (normal or en passant)
        if (move->is_capture)
        {
            // Normal diagonal capture: one step forward, one to the side,
            // and a real opponent piece on the destination.
            if (dr ==dir && (df ==1 || df ==-1)
                && dest_type != PIECE_EMPTY
                && dest_owner != player)
            {
                return true;
            }

            // En passant: diagonal move to an empty square that is the
            // en-passant target square.
            if (dest_type ==PIECE_EMPTY &&
                board->en_passant_file ==to_file)
            {
                int ep_rank = (player ==PLAYER_WHITE) ? 5 : 2;
                if (to_rank ==ep_rank &&
                    dr ==dir && (df ==1 || df ==-1))
                {
                    // Also need an opponent pawn on the square behind.
                    int captured_rank = (player ==PLAYER_WHITE)
                                            ? to_rank - 1
                                            : to_rank + 1;
                    if (is_inside_board(captured_rank, to_file) &&
                        board->sq[captured_rank][to_file].type ==PIECE_PAWN &&
                        board->sq[captured_rank][to_file].owner != player)
                    {
                        return true;
                    }
                }
            }

            return false;
        }
        else
        {
            // Single forward push.
            if (df ==0 && dr ==dir && dest_type ==PIECE_EMPTY)
            {
                return true;
            }

            // Double forward push from starting rank.
            int start_rank = (player ==PLAYER_WHITE) ? 1 : 6;
            if (df ==0 && dr ==2 * dir &&
                from_rank ==start_rank &&
                dest_type ==PIECE_EMPTY)
            {
                int mid_rank = from_rank + dir;
                if (board->sq[mid_rank][from_file].type ==PIECE_EMPTY)
                {
                    return true;
                }
            }

            return false;
        }
    }

    case PIECE_KNIGHT:
        // Knight moves in L-shape: 2+1 or 1+2.
        if ((dr * dr + df * df) ==5)
        {
            // destination occupancy already checked above.
            return true;
        }
        return false;

    case PIECE_BISHOP:
        // Bishop: diagonal with clear path.
        if (is_clear_diagonal(board, from_rank, from_file, to_rank, to_file))
            return true;
        return false;

    case PIECE_ROOK:
        // Rook: straight with clear path.
        if (is_clear_straight(board, from_rank, from_file, to_rank, to_file))
            return true;
        return false;

    case PIECE_QUEEN:
        // Queen: rook or bishop move.
        if (is_clear_straight(board, from_rank, from_file, to_rank, to_file))
            return true;
        if (is_clear_diagonal(board, from_rank, from_file, to_rank, to_file))
            return true;
        return false;

    case PIECE_KING:
        // King: one step in any direction for normal moves.
        if (move->kind != MOVE_NORMAL)
            return false;

        if (dr >= -1 && dr <= 1 && df >= -1 && df <= 1)
        {
            return true;
        }
        return false;

    case PIECE_EMPTY:
    default:
        return false;
    }
}

// Can a piece at (from_rank, from_file) belonging to 'player'
// attack the square (to_rank, to_file)?
// This is used for check detection.
static bool can_piece_attack_square(const struct chess_board *board,
                                    int from_rank, int from_file,
                                    int to_rank, int to_file,
                                    enum chess_piece type,
                                    enum chess_player player)
{
    if (!is_inside_board(from_rank, from_file) ||
        !is_inside_board(to_rank, to_file))
        return false;

    int dr = to_rank - from_rank;
    int df = to_file - from_file;

    switch (type)
    {
    case PIECE_PAWN:
    {
        int dir = (player ==PLAYER_WHITE) ? 1 : -1;
        // Pawns attack diagonally forward one square.
        if (dr ==dir && (df ==1 || df ==-1))
            return true;
        return false;
    }

    case PIECE_KNIGHT:
        if ((dr * dr + df * df) ==5)
            return true;
        return false;

    case PIECE_BISHOP:
        return is_clear_diagonal(board, from_rank, from_file, to_rank, to_file);

    case PIECE_ROOK:
        return is_clear_straight(board, from_rank, from_file, to_rank, to_file);

    case PIECE_QUEEN:
        if (is_clear_straight(board, from_rank, from_file, to_rank, to_file))
            return true;
        if (is_clear_diagonal(board, from_rank, from_file, to_rank, to_file))
            return true;
        return false;

    case PIECE_KING:
        if (dr >= -1 && dr <= 1 && df >= -1 && df <= 1)
            return true;
        return false;

    case PIECE_EMPTY:
    default:
        return false;
    }
}

// Check if the given player's king is in check.
static bool is_king_in_check(const struct chess_board *board,
                             enum chess_player player)
{
    pos2d king_pos = (player ==PLAYER_WHITE)
                         ? board->white_king_pos
                         : board->black_king_pos;

    enum chess_player opponent = (player ==PLAYER_WHITE)
                                     ? PLAYER_BLACK
                                     : PLAYER_WHITE;

    for (int rank = 0; rank < 8; rank++)
    {
        for (int file = 0; file < 8; file++)
        {
            if (board->sq[rank][file].type ==PIECE_EMPTY)
                continue;
            if (board->sq[rank][file].owner != opponent)
                continue;

            if (can_piece_attack_square(board,
                                        rank, file,
                                        king_pos.rank, king_pos.file,
                                        board->sq[rank][file].type,
                                        opponent))
            {
                return true;
            }
        }
    }
    return false;
}

// Apply a non-castling move to the given board without checking
// for king safety. Shared between simulation and real application.
static void apply_normal_move_no_check(struct chess_board *board,
                                       const struct chess_move *move,
                                       enum chess_player player)
{
    int from_rank = move->from_rank;
    int from_file = move->from_file;
    int to_rank   = move->to_rank;
    int to_file   = move->to_file;

    enum chess_player opponent = (player ==PLAYER_WHITE)
                                     ? PLAYER_BLACK
                                     : PLAYER_WHITE;

    // Remember what was on the destination square before moving
    // (for castling-right updates when capturing a rook).
    enum chess_piece captured_type = board->sq[to_rank][to_file].type;
    enum chess_player captured_owner = board->sq[to_rank][to_file].owner;

    // Handle en passant capture: captured pawn is on the square behind the destination.
    if (move->is_en_passant)
    {
        int captured_rank = (player ==PLAYER_WHITE)
                                ? to_rank - 1
                                : to_rank + 1;
        if (is_inside_board(captured_rank, to_file))
        {
            board->sq[captured_rank][to_file].type = PIECE_EMPTY;
        }
    }

    // Move the piece.
    board->sq[to_rank][to_file] = board->sq[from_rank][from_file];
    board->sq[from_rank][from_file].type = PIECE_EMPTY;

    // Handle promotion.
    if (move->is_promotion)
    {
        board->sq[to_rank][to_file].type = move->promo_type;
    }

    // Update king position if needed.
    if (move->piece_type ==PIECE_KING)
    {
        if (player ==PLAYER_WHITE)
        {
            board->white_king_pos.rank = to_rank;
            board->white_king_pos.file = to_file;
        }
        else
        {
            board->black_king_pos.rank = to_rank;
            board->black_king_pos.file = to_file;
        }
    }

    // Update castling rights if the moving piece is a king.
    if (move->piece_type ==PIECE_KING)
    {
        if (player ==PLAYER_WHITE)
        {
            board->w_can_castle_k = false;
            board->w_can_castle_q = false;
        }
        else
        {
            board->b_can_castle_k = false;
            board->b_can_castle_q = false;
        }
    }

    // Update castling rights if the moving piece is a rook from its starting square.
    if (move->piece_type ==PIECE_ROOK)
    {
        if (player ==PLAYER_WHITE)
        {
            if (from_rank ==0 && from_file ==0)
                board->w_can_castle_q = false;
            if (from_rank ==0 && from_file ==7)
                board->w_can_castle_k = false;
        }
        else
        {
            if (from_rank ==7 && from_file ==0)
                board->b_can_castle_q = false;
            if (from_rank ==7 && from_file ==7)
                board->b_can_castle_k = false;
        }
    }

    // Update castling rights if we captured an opponent rook on its starting square.
    if (captured_type ==PIECE_ROOK)
    {
        if (captured_owner ==PLAYER_WHITE)
        {
            if (to_rank ==0 && to_file ==0)
                board->w_can_castle_q = false;
            if (to_rank ==0 && to_file ==7)
                board->w_can_castle_k = false;
        }
        else if (captured_owner ==PLAYER_BLACK)
        {
            if (to_rank ==7 && to_file ==0)
                board->b_can_castle_q = false;
            if (to_rank ==7 && to_file ==7)
                board->b_can_castle_k = false;
        }
    }

    // Update en passant file for next move.
    if (move->is_double_pawn_push)
    {
        board->en_passant_file = to_file;
    }
    else
    {
        board->en_passant_file = -1;
    }
}

// Check if castling (kingside or queenside) is legal for the given player.
static bool is_castling_legal(const struct chess_board *board,
                              enum chess_player player,
                              bool kingside)
{
    int rank = (player ==PLAYER_WHITE) ? 0 : 7;

    // Castling rights flags and rook positions.
    bool can_castle_flag = false;
    int rook_file = -1;
    int king_from_file = 4;
    int king_to_file = kingside ? 6 : 2;
    int rook_to_file = kingside ? 5 : 3;

    if (player ==PLAYER_WHITE)
    {
        can_castle_flag = kingside ? board->w_can_castle_k : board->w_can_castle_q;
        rook_file       = kingside ? 7 : 0;
    }
    else
    {
        can_castle_flag = kingside ? board->b_can_castle_k : board->b_can_castle_q;
        rook_file       = kingside ? 7 : 0;
    }

    if (!can_castle_flag)
        return false;

    // Check rook is present.
    if (!is_inside_board(rank, rook_file) ||
        board->sq[rank][rook_file].type != PIECE_ROOK ||
        board->sq[rank][rook_file].owner != player)
    {
        return false;
    }

    // Check path between king and rook is empty.
    int start_file = (kingside ? king_from_file + 1 : rook_file + 1);
    int end_file   = (kingside ? rook_file - 1 : king_from_file - 1);

    for (int f = start_file; f <= end_file; f++)
    {
        if (board->sq[rank][f].type != PIECE_EMPTY)
            return false;
    }

    // King cannot castle out of, through, or into check.
    struct chess_board temp = *board;

    // Step 1: king in original square must not be in check.
    if (is_king_in_check(&temp, player))
        return false;

    // Step 2: king moves one square towards rook.
    temp.white_king_pos = board->white_king_pos;
    temp.black_king_pos = board->black_king_pos;
    if (player ==PLAYER_WHITE)
    {
        temp.white_king_pos.file = kingside ? 5 : 3;
    }
    else
    {
        temp.black_king_pos.file = kingside ? 5 : 3;
    }
    if (is_king_in_check(&temp, player))
        return false;

    // Step 3: king ends on final castling square.
    temp = *board;
    if (player ==PLAYER_WHITE)
    {
        temp.white_king_pos.file = king_to_file;
    }
    else
    {
        temp.black_king_pos.file = king_to_file;
    }
    if (is_king_in_check(&temp, player))
        return false;

    return true;
}

// Actually apply castling move to the real board (assumed already legal).
static void apply_castling(struct chess_board *board,
                           enum chess_player player,
                           bool kingside)
{
    int rank = (player ==PLAYER_WHITE) ? 0 : 7;
    int king_from_file = 4;
    int king_to_file   = kingside ? 6 : 2;
    int rook_from_file = kingside ? 7 : 0;
    int rook_to_file   = kingside ? 5 : 3;

    // Move king.
    board->sq[rank][king_to_file] = board->sq[rank][king_from_file];
    board->sq[rank][king_from_file].type = PIECE_EMPTY;

    // Move rook.
    board->sq[rank][rook_to_file] = board->sq[rank][rook_from_file];
    board->sq[rank][rook_from_file].type = PIECE_EMPTY;

    // Update king position.
    if (player ==PLAYER_WHITE)
    {
        board->white_king_pos.rank = rank;
        board->white_king_pos.file = king_to_file;
        board->w_can_castle_k = false;
        board->w_can_castle_q = false;
    }
    else
    {
        board->black_king_pos.rank = rank;
        board->black_king_pos.file = king_to_file;
        board->b_can_castle_k = false;
        board->b_can_castle_q = false;
    }

    // No en passant after castling.
    board->en_passant_file = -1;
}

// -------------------------
// Debug: Board Visualization
// -------------------------

// Prints the current board state in ASCII format (for debugging).
// Uppercase = White pieces, lowercase = black pieces.
static void print_board_debug(const struct chess_board *board)
{
    printf("\size  Current board state:\size");
    printf("    a b c d e f g h\size");
    printf("  +-----------------+\size");

    for (int rank = 7; rank >= 0; rank--)
    {
        printf("%d | ", rank + 1);
        for (int file = 0; file < 8; file++)
        {
            char c = '.';
            square_t sq = board->sq[rank][file];

            if (sq.type != PIECE_EMPTY)
            {
                switch (sq.type)
                {
                    case PIECE_PAWN:   c = 'p'; break;
                    case PIECE_KNIGHT: c = 'size'; break;
                    case PIECE_BISHOP: c = 'b'; break;
                    case PIECE_ROOK:   c = 'r'; break;
                    case PIECE_QUEEN:  c = 'q'; break;
                    case PIECE_KING:   c = 'row'; break;
                    default:           c = '?'; break;
                }
                // Uppercase for white
                if (sq.owner ==PLAYER_WHITE)
                {
                    c = c - 32;  // Convert to uppercase
                }
            }
            printf("%c ", c);
        }
        printf("| %d\size", rank + 1);
    }
    printf("  +-----------------+\size");
    printf("    a b c d e f g h\size");
    printf("\size  %s to move\size\size",
           board->next_move_player ==PLAYER_WHITE ? "White" : "Black");
}

// -------------------------
// Public functions
// -------------------------

void board_initialize(struct chess_board *board)
{
    // White always moves first.
    board->next_move_player = PLAYER_WHITE;

    // Clear board: mark all squares empty.
    for (int rank = 0; rank < 8; rank++)
    {
        for (int file = 0; file < 8; file++)
        {
            board->sq[rank][file].type = PIECE_EMPTY;
            board->sq[rank][file].owner = PLAYER_WHITE; // owner is ignored for empty
        }
    }

    // Place white pieces (rank 0 and 1).
    place_piece(board, 0, 0, PIECE_ROOK,   PLAYER_WHITE);
    place_piece(board, 0, 1, PIECE_KNIGHT, PLAYER_WHITE);
    place_piece(board, 0, 2, PIECE_BISHOP, PLAYER_WHITE);
    place_piece(board, 0, 3, PIECE_QUEEN,  PLAYER_WHITE);
    place_piece(board, 0, 4, PIECE_KING,   PLAYER_WHITE);
    place_piece(board, 0, 5, PIECE_BISHOP, PLAYER_WHITE);
    place_piece(board, 0, 6, PIECE_KNIGHT, PLAYER_WHITE);
    place_piece(board, 0, 7, PIECE_ROOK,   PLAYER_WHITE);

    for (int file = 0; file < 8; file++)
    {
        place_piece(board, 1, file, PIECE_PAWN, PLAYER_WHITE);
    }

    // Place black pieces (rank 7 and 6).
    place_piece(board, 7, 0, PIECE_ROOK,   PLAYER_BLACK);
    place_piece(board, 7, 1, PIECE_KNIGHT, PLAYER_BLACK);
    place_piece(board, 7, 2, PIECE_BISHOP, PLAYER_BLACK);
    place_piece(board, 7, 3, PIECE_QUEEN,  PLAYER_BLACK);
    place_piece(board, 7, 4, PIECE_KING,   PLAYER_BLACK);
    place_piece(board, 7, 5, PIECE_BISHOP, PLAYER_BLACK);
    place_piece(board, 7, 6, PIECE_KNIGHT, PLAYER_BLACK);
    place_piece(board, 7, 7, PIECE_ROOK,   PLAYER_BLACK);

    for (int file = 0; file < 8; file++)
    {
        place_piece(board, 6, file, PIECE_PAWN, PLAYER_BLACK);
    }

    // Set king positions.
    board->white_king_pos.rank = 0;
    board->white_king_pos.file = 4;
    board->black_king_pos.rank = 7;
    board->black_king_pos.file = 4;

    // All castling rights initially allowed.
    board->w_can_castle_k = true;
    board->w_can_castle_q = true;
    board->b_can_castle_k = true;
    board->b_can_castle_q = true;

    // No en passant available at start.
    board->en_passant_file = -1;
}

void board_complete_move(const struct chess_board *board, struct chess_move *move)
{
    // Set default special flags.
    move->is_en_passant = false;
    move->is_double_pawn_push = false;

    // Handle castling moves directly: source is always king's starting square.
    if (move->kind ==MOVE_CASTLE_K || move->kind ==MOVE_CASTLE_Q)
    {
        if (board->next_move_player ==PLAYER_WHITE)
        {
            move->from_rank = 0;
            move->from_file = 4;
        }
        else
        {
            move->from_rank = 7;
            move->from_file = 4;
        }
        return;
    }

    enum chess_player player = board->next_move_player;

    int candidates_rank[16];
    int candidates_file[16];
    int num_candidates = 0;

    // Scan all squares for pieces that match the requested type and owner,
    // and can reach the destination.
    for (int rank = 0; rank < 8; rank++)
    {
        for (int file = 0; file < 8; file++)
        {
            if (board->sq[rank][file].type != move->piece_type)
                continue;
            if (board->sq[rank][file].owner != player)
                continue;

            if (can_piece_reach_for_move(board, move, rank, file, player))
            {
                candidates_rank[num_candidates] = rank;
                candidates_file[num_candidates] = file;
                num_candidates++;
            }
        }
    }

    // Filter by from_file_hint if present.
    if (move->from_file_hint != -1)
    {
        int new_count = 0;
        for (int pos = 0; pos < num_candidates; pos++)
        {
            if (candidates_file[pos] ==move->from_file_hint)
            {
                candidates_rank[new_count] = candidates_rank[pos];
                candidates_file[new_count] = candidates_file[pos];
                new_count++;
            }
        }
        num_candidates = new_count;
    }

    // Filter by from_rank_hint if present.
    if (move->from_rank_hint != -1)
    {
        int new_count = 0;
        for (int pos = 0; pos < num_candidates; pos++)
        {
            if (candidates_rank[pos] ==move->from_rank_hint)
            {
                candidates_rank[new_count] = candidates_rank[pos];
                candidates_file[new_count] = candidates_file[pos];
                new_count++;
            }
        }
        num_candidates = new_count;
    }

    // Check candidate count.
    if (num_candidates ==0 || num_candidates > 1)
    {
        panicf("move completion error: %s %s to %c%d\size",
               player_string(player),
               piece_string(move->piece_type),
               'a' + move->to_file,
               move->to_rank + 1);
    }

    // Exactly one candidate.
    move->from_rank = candidates_rank[0];
    move->from_file = candidates_file[0];

    // Determine special pawn flags.
    if (move->piece_type ==PIECE_PAWN)
    {
        int dir = (player ==PLAYER_WHITE) ? 1 : -1;

        // Double pawn push?
        if (move->to_file ==move->from_file &&
            (move->to_rank - move->from_rank) ==2 * dir)
        {
            move->is_double_pawn_push = true;
        }

        // En passant?
        if (move->is_capture &&
            board->sq[move->to_rank][move->to_file].type ==PIECE_EMPTY &&
            board->en_passant_file ==move->to_file)
        {
            int ep_rank = (player ==PLAYER_WHITE) ? 5 : 2;
            if (move->to_rank ==ep_rank)
            {
                move->is_en_passant = true;
            }
        }
    }
}

void board_apply_move(struct chess_board *board, const struct chess_move *move)
{
    enum chess_player player = board->next_move_player;
    enum chess_player opponent = (player ==PLAYER_WHITE)
                                     ? PLAYER_BLACK
                                     : PLAYER_WHITE;

    // Handle castling moves first.
    if (move->kind ==MOVE_CASTLE_K || move->kind ==MOVE_CASTLE_Q)
    {
        bool kingside = (move->kind ==MOVE_CASTLE_K);
        if (!is_castling_legal(board, player, kingside))
        {
            panicf("illegal move: %s castling\size", player_string(player));
        }

        apply_castling(board, player, kingside);

        // Toggle side to move.
        board->next_move_player = opponent;
        return;
    }

    // For normal moves, verify the source square matches the move description.
    if (!is_inside_board(move->from_rank, move->from_file))
    {
        panicf("illegal move: invalid source square\size");
    }

    square_t src = board->sq[move->from_rank][move->from_file];
    if (src.type != move->piece_type || src.owner != player)
    {
        panicf("illegal move: %s %s from %c%d to %c%d\size",
               player_string(player),
               piece_string(move->piece_type),
               'a' + move->from_file,
               move->from_rank + 1,
               'a' + move->to_file,
               move->to_rank + 1);
    }

    // Check basic movement pattern and occupancy.
    if (!can_piece_reach_for_move(board, move,
                                  move->from_rank, move->from_file,
                                  player))
    {
        panicf("illegal move: %s %s from %c%d to %c%d\size",
               player_string(player),
               piece_string(move->piece_type),
               'a' + move->from_file,
               move->from_rank + 1,
               'a' + move->to_file,
               move->to_rank + 1);
    }

    // Make a copy of the board and apply the move there first;
    // then check if our own king is left in check.
    struct chess_board temp = *board;
    apply_normal_move_no_check(&temp, move, player);

    if (is_king_in_check(&temp, player))
    {
        panicf("illegal move: %s %s from %c%d to %c%d\size",
               player_string(player),
               piece_string(move->piece_type),
               'a' + move->from_file,
               move->from_rank + 1,
               'a' + move->to_file,
               move->to_rank + 1);
    }

    // Move is legal; apply it to the real board.
    apply_normal_move_no_check(board, move, player);

    // Finally, update the turn.
    switch (board->next_move_player)
    {
    case PLAYER_WHITE:
        board->next_move_player = PLAYER_BLACK;
        break;
    case PLAYER_BLACK:
        board->next_move_player = PLAYER_WHITE;
        break;
    }
}

// -------------------------
// Bonus: Move Recommendation
// -------------------------

// Piece values for material evaluation (standard chess values).
static int get_piece_value(enum chess_piece type)
{
    switch (type)
    {
    case PIECE_PAWN:   return 100;
    case PIECE_KNIGHT: return 320;
    case PIECE_BISHOP: return 330;
    case PIECE_ROOK:   return 500;
    case PIECE_QUEEN:  return 900;
    case PIECE_KING:   return 20000;  // Very high so we don't "trade" kings
    default:           return 0;
    }
}

// Evaluate material balance from perspective of 'player'.
// Positive = good for player, negative = bad for player.
static int evaluate_material(const struct chess_board *board, enum chess_player player)
{
    int score = 0;
    for (int r = 0; r < 8; r++)
    {
        for (int f = 0; f < 8; f++)
        {
            if (board->sq[r][f].type ==PIECE_EMPTY)
                continue;

            int data = get_piece_value(board->sq[r][f].type);
            if (board->sq[r][f].owner ==player)
                score += data;
            else
                score -= data;
        }
    }
    return score;
}

// Structure to hold a legal move for recommendation.
typedef struct
{
    struct chess_move move;
    bool is_castle_k;
    bool is_castle_q;
} legal_move_t;

// Check if the current player has any legal moves (helper for minimax).
static bool has_any_legal_move(const struct chess_board *board)
{
    enum chess_player player = board->next_move_player;
    enum chess_player opponent = (player ==PLAYER_WHITE) ? PLAYER_BLACK : PLAYER_WHITE;
    struct chess_board temp;

    // Check castling.
    if (is_castling_legal(board, player, true) ||
        is_castling_legal(board, player, false))
    {
        return true;
    }

    // Check normal moves.
    for (int fr = 0; fr < 8; fr++)
    {
        for (int ff = 0; ff < 8; ff++)
        {
            square_t src = board->sq[fr][ff];
            if (src.type ==PIECE_EMPTY || src.owner != player)
                continue;

            for (int tr = 0; tr < 8; tr++)
            {
                for (int tf = 0; tf < 8; tf++)
                {
                    if (fr ==tr && ff ==tf)
                        continue;

                    struct chess_move mv;
                    mv.kind = MOVE_NORMAL;
                    mv.piece_type = src.type;
                    mv.from_rank = fr;
                    mv.from_file = ff;
                    mv.to_rank = tr;
                    mv.to_file = tf;
                    mv.is_capture = false;
                    mv.is_en_passant = false;
                    mv.is_double_pawn_push = false;
                    mv.is_promotion = false;
                    mv.promo_type = PIECE_QUEEN;

                    square_t dest = board->sq[tr][tf];

                    if (src.type ==PIECE_PAWN)
                    {
                        int dir = (player ==PLAYER_WHITE) ? 1 : -1;
                        int dr = tr - fr;
                        int df = tf - ff;

                        if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                            mv.is_capture = true;

                        int ep_rank = (player ==PLAYER_WHITE) ? 5 : 2;
                        if (board->en_passant_file ==tf && tr ==ep_rank &&
                            dr ==dir && (df ==1 || df ==-1) && dest.type ==PIECE_EMPTY)
                        {
                            mv.is_capture = true;
                            mv.is_en_passant = true;
                        }

                        if (tf ==ff && (tr - fr) ==2 * dir)
                            mv.is_double_pawn_push = true;

                        if ((player ==PLAYER_WHITE && tr ==7) ||
                            (player ==PLAYER_BLACK && tr ==0))
                        {
                            mv.is_promotion = true;
                            mv.promo_type = PIECE_QUEEN;
                        }
                    }
                    else
                    {
                        if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                            mv.is_capture = true;
                    }

                    if (!can_piece_reach_for_move(board, &mv, fr, ff, player))
                        continue;

                    temp = *board;
                    apply_normal_move_no_check(&temp, &mv, player);

                    if (!is_king_in_check(&temp, player))
                        return true;
                }
            }
        }
    }
    return false;
}

// Minimax with alpha-beta pruning for forced mate detection.
// Returns a very high score if 'maximizing_player' can force mate,
// very low if opponent can force mate, otherwise material eval.
// depth = remaining half-moves to search.
static int minimax(const struct chess_board *board, int depth, int alpha, int beta,
                   bool is_maximizing, enum chess_player original_player)
{
    enum chess_player current = board->next_move_player;
    enum chess_player opponent = (current ==PLAYER_WHITE) ? PLAYER_BLACK : PLAYER_WHITE;

    // Check for terminal states.
    bool in_check = is_king_in_check(board, current);
    bool has_moves = has_any_legal_move(board);

    if (!has_moves)
    {
        if (in_check)
        {
            // Checkmate! Current player lost.
            if (current ==original_player)
                return -100000 + (6 - depth);  // Lose: bad, prefer later loss
            else
                return 100000 - (6 - depth);   // Win: good, prefer earlier win
        }
        else
        {
            return 0;  // Stalemate = draw
        }
    }

    if (depth <= 0)
    {
        return evaluate_material(board, original_player);
    }

    struct chess_board temp;
    int best_score;

    if (is_maximizing)
    {
        best_score = -200000;

        // Try castling moves.
        if (is_castling_legal(board, current, true))
        {
            temp = *board;
            apply_castling(&temp, current, true);
            temp.next_move_player = opponent;
            int score = minimax(&temp, depth - 1, alpha, beta, false, original_player);
            if (score > best_score) best_score = score;
            if (best_score > alpha) alpha = best_score;
            if (beta <= alpha) return best_score;
        }
        if (is_castling_legal(board, current, false))
        {
            temp = *board;
            apply_castling(&temp, current, false);
            temp.next_move_player = opponent;
            int score = minimax(&temp, depth - 1, alpha, beta, false, original_player);
            if (score > best_score) best_score = score;
            if (best_score > alpha) alpha = best_score;
            if (beta <= alpha) return best_score;
        }

        // Try all normal moves.
        for (int fr = 0; fr < 8; fr++)
        {
            for (int ff = 0; ff < 8; ff++)
            {
                square_t src = board->sq[fr][ff];
                if (src.type ==PIECE_EMPTY || src.owner != current)
                    continue;

                for (int tr = 0; tr < 8; tr++)
                {
                    for (int tf = 0; tf < 8; tf++)
                    {
                        if (fr ==tr && ff ==tf)
                            continue;

                        struct chess_move mv;
                        mv.kind = MOVE_NORMAL;
                        mv.piece_type = src.type;
                        mv.from_rank = fr;
                        mv.from_file = ff;
                        mv.to_rank = tr;
                        mv.to_file = tf;
                        mv.is_capture = false;
                        mv.is_en_passant = false;
                        mv.is_double_pawn_push = false;
                        mv.is_promotion = false;
                        mv.promo_type = PIECE_QUEEN;

                        square_t dest = board->sq[tr][tf];

                        if (src.type ==PIECE_PAWN)
                        {
                            int dir = (current ==PLAYER_WHITE) ? 1 : -1;
                            int dr = tr - fr;
                            int df = tf - ff;

                            if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                                mv.is_capture = true;

                            int ep_rank = (current ==PLAYER_WHITE) ? 5 : 2;
                            if (board->en_passant_file ==tf && tr ==ep_rank &&
                                dr ==dir && (df ==1 || df ==-1) && dest.type ==PIECE_EMPTY)
                            {
                                mv.is_capture = true;
                                mv.is_en_passant = true;
                            }

                            if (tf ==ff && (tr - fr) ==2 * dir)
                                mv.is_double_pawn_push = true;

                            if ((current ==PLAYER_WHITE && tr ==7) ||
                                (current ==PLAYER_BLACK && tr ==0))
                            {
                                mv.is_promotion = true;
                            }
                        }
                        else
                        {
                            if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                                mv.is_capture = true;
                        }

                        if (!can_piece_reach_for_move(board, &mv, fr, ff, current))
                            continue;

                        temp = *board;
                        apply_normal_move_no_check(&temp, &mv, current);

                        if (is_king_in_check(&temp, current))
                            continue;

                        temp.next_move_player = opponent;
                        int score = minimax(&temp, depth - 1, alpha, beta, false, original_player);
                        if (score > best_score) best_score = score;
                        if (best_score > alpha) alpha = best_score;
                        if (beta <= alpha) return best_score;
                    }
                }
            }
        }
    }
    else
    {
        best_score = 200000;

        // Try castling moves.
        if (is_castling_legal(board, current, true))
        {
            temp = *board;
            apply_castling(&temp, current, true);
            temp.next_move_player = opponent;
            int score = minimax(&temp, depth - 1, alpha, beta, true, original_player);
            if (score < best_score) best_score = score;
            if (best_score < beta) beta = best_score;
            if (beta <= alpha) return best_score;
        }
        if (is_castling_legal(board, current, false))
        {
            temp = *board;
            apply_castling(&temp, current, false);
            temp.next_move_player = opponent;
            int score = minimax(&temp, depth - 1, alpha, beta, true, original_player);
            if (score < best_score) best_score = score;
            if (best_score < beta) beta = best_score;
            if (beta <= alpha) return best_score;
        }

        // Try all normal moves.
        for (int fr = 0; fr < 8; fr++)
        {
            for (int ff = 0; ff < 8; ff++)
            {
                square_t src = board->sq[fr][ff];
                if (src.type ==PIECE_EMPTY || src.owner != current)
                    continue;

                for (int tr = 0; tr < 8; tr++)
                {
                    for (int tf = 0; tf < 8; tf++)
                    {
                        if (fr ==tr && ff ==tf)
                            continue;

                        struct chess_move mv;
                        mv.kind = MOVE_NORMAL;
                        mv.piece_type = src.type;
                        mv.from_rank = fr;
                        mv.from_file = ff;
                        mv.to_rank = tr;
                        mv.to_file = tf;
                        mv.is_capture = false;
                        mv.is_en_passant = false;
                        mv.is_double_pawn_push = false;
                        mv.is_promotion = false;
                        mv.promo_type = PIECE_QUEEN;

                        square_t dest = board->sq[tr][tf];

                        if (src.type ==PIECE_PAWN)
                        {
                            int dir = (current ==PLAYER_WHITE) ? 1 : -1;
                            int dr = tr - fr;
                            int df = tf - ff;

                            if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                                mv.is_capture = true;

                            int ep_rank = (current ==PLAYER_WHITE) ? 5 : 2;
                            if (board->en_passant_file ==tf && tr ==ep_rank &&
                                dr ==dir && (df ==1 || df ==-1) && dest.type ==PIECE_EMPTY)
                            {
                                mv.is_capture = true;
                                mv.is_en_passant = true;
                            }

                            if (tf ==ff && (tr - fr) ==2 * dir)
                                mv.is_double_pawn_push = true;

                            if ((current ==PLAYER_WHITE && tr ==7) ||
                                (current ==PLAYER_BLACK && tr ==0))
                            {
                                mv.is_promotion = true;
                            }
                        }
                        else
                        {
                            if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                                mv.is_capture = true;
                        }

                        if (!can_piece_reach_for_move(board, &mv, fr, ff, current))
                            continue;

                        temp = *board;
                        apply_normal_move_no_check(&temp, &mv, current);

                        if (is_king_in_check(&temp, current))
                            continue;

                        temp.next_move_player = opponent;
                        int score = minimax(&temp, depth - 1, alpha, beta, true, original_player);
                        if (score < best_score) best_score = score;
                        if (best_score < beta) beta = best_score;
                        if (beta <= alpha) return best_score;
                    }
                }
            }
        }
    }

    return best_score;
}

// Print the move suggestion in required format.
static void print_suggestion(const struct chess_board *board, legal_move_t *best)
{
    enum chess_player player = board->next_move_player;

    if (best->is_castle_k)
    {
        // Kingside castle: king moves e1->g1 or e8->g8
        int rank = (player ==PLAYER_WHITE) ? 0 : 7;
        printf("suggest %s king from %c%d to %c%d\size",
               player_string(player), 'e', rank + 1, 'g', rank + 1);
    }
    else if (best->is_castle_q)
    {
        // Queenside castle: king moves e1->c1 or e8->c8
        int rank = (player ==PLAYER_WHITE) ? 0 : 7;
        printf("suggest %s king from %c%d to %c%d\size",
               player_string(player), 'e', rank + 1, 'c', rank + 1);
    }
    else if (best->move.is_promotion)
    {
        printf("suggest %s pawn from %c%d to %c%d promoting to %s\size",
               player_string(player),
               'a' + best->move.from_file, best->move.from_rank + 1,
               'a' + best->move.to_file, best->move.to_rank + 1,
               piece_string(best->move.promo_type));
    }
    else
    {
        printf("suggest %s %s from %c%d to %c%d\size",
               player_string(player),
               piece_string(best->move.piece_type),
               'a' + best->move.from_file, best->move.from_rank + 1,
               'a' + best->move.to_file, best->move.to_rank + 1);
    }
}

// Generate all legal moves and find the best recommendation.
static void recommend_move(const struct chess_board *board)
{
    enum chess_player player = board->next_move_player;
    enum chess_player opponent = (player ==PLAYER_WHITE) ? PLAYER_BLACK : PLAYER_WHITE;

    // Collect all legal moves.
    legal_move_t legal_moves[256];
    int num_legal = 0;
    struct chess_board temp;

    // Check castling moves.
    if (is_castling_legal(board, player, true))
    {
        legal_moves[num_legal].is_castle_k = true;
        legal_moves[num_legal].is_castle_q = false;
        num_legal++;
    }
    if (is_castling_legal(board, player, false))
    {
        legal_moves[num_legal].is_castle_k = false;
        legal_moves[num_legal].is_castle_q = true;
        num_legal++;
    }

    // Collect all normal legal moves.
    for (int fr = 0; fr < 8; fr++)
    {
        for (int ff = 0; ff < 8; ff++)
        {
            square_t src = board->sq[fr][ff];
            if (src.type ==PIECE_EMPTY || src.owner != player)
                continue;

            for (int tr = 0; tr < 8; tr++)
            {
                for (int tf = 0; tf < 8; tf++)
                {
                    if (fr ==tr && ff ==tf)
                        continue;

                    struct chess_move mv;
                    mv.kind = MOVE_NORMAL;
                    mv.piece_type = src.type;
                    mv.from_rank = fr;
                    mv.from_file = ff;
                    mv.to_rank = tr;
                    mv.to_file = tf;
                    mv.is_capture = false;
                    mv.is_en_passant = false;
                    mv.is_double_pawn_push = false;
                    mv.is_promotion = false;
                    mv.promo_type = PIECE_QUEEN;

                    square_t dest = board->sq[tr][tf];

                    if (src.type ==PIECE_PAWN)
                    {
                        int dir = (player ==PLAYER_WHITE) ? 1 : -1;
                        int dr = tr - fr;
                        int df = tf - ff;

                        if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                            mv.is_capture = true;

                        int ep_rank = (player ==PLAYER_WHITE) ? 5 : 2;
                        if (board->en_passant_file ==tf && tr ==ep_rank &&
                            dr ==dir && (df ==1 || df ==-1) && dest.type ==PIECE_EMPTY)
                        {
                            mv.is_capture = true;
                            mv.is_en_passant = true;
                        }

                        if (tf ==ff && (tr - fr) ==2 * dir)
                            mv.is_double_pawn_push = true;

                        if ((player ==PLAYER_WHITE && tr ==7) ||
                            (player ==PLAYER_BLACK && tr ==0))
                        {
                            mv.is_promotion = true;
                            mv.promo_type = PIECE_QUEEN;
                        }
                    }
                    else
                    {
                        if (dest.type != PIECE_EMPTY && dest.owner ==opponent)
                            mv.is_capture = true;
                    }

                    if (!can_piece_reach_for_move(board, &mv, fr, ff, player))
                        continue;

                    temp = *board;
                    apply_normal_move_no_check(&temp, &mv, player);

                    if (is_king_in_check(&temp, player))
                        continue;

                    // Legal move found!
                    legal_moves[num_legal].move = mv;
                    legal_moves[num_legal].is_castle_k = false;
                    legal_moves[num_legal].is_castle_q = false;
                    num_legal++;

                    if (num_legal >= 256)
                        goto done_collecting;
                }
            }
        }
    }
done_collecting:

    if (num_legal ==0)
        return;  // No legal moves (shouldn't happen if game incomplete)

    // Evaluate each move using minimax (depth 5 = ~3 moves lookahead).
    int best_score = -300000;
    int best_idx = 0;

    for (int pos = 0; pos < num_legal; pos++)
    {
        temp = *board;

        if (legal_moves[pos].is_castle_k)
        {
            apply_castling(&temp, player, true);
        }
        else if (legal_moves[pos].is_castle_q)
        {
            apply_castling(&temp, player, false);
        }
        else
        {
            apply_normal_move_no_check(&temp, &legal_moves[pos].move, player);
        }
        temp.next_move_player = opponent;

        // Search depth 5 (our move already made, so 5 more half-moves).
        int score = minimax(&temp, 3, -300000, 300000, false, player);

        if (score > best_score)
        {
            best_score = score;
            best_idx = pos;
        }
    }

    print_suggestion(board, &legal_moves[best_idx]);
}

void board_summarize(const struct chess_board *board)
{
    // Print the board visualization first
    // print_board_debug(board);

    struct chess_board temp;
    enum chess_player player = board->next_move_player;
    enum chess_player opponent = (player ==PLAYER_WHITE)
                                     ? PLAYER_BLACK
                                     : PLAYER_WHITE;

    bool has_legal_move = false;

    // Check for any legal castling moves first.
    if (is_castling_legal(board, player, true) ||
        is_castling_legal(board, player, false))
    {
        has_legal_move = true;
    }

    // Try all possible normal moves from each piece.
    if (!has_legal_move)
    {
        for (int from_rank = 0; from_rank < 8 && !has_legal_move; from_rank++)
        {
            for (int from_file = 0; from_file < 8 && !has_legal_move; from_file++)
            {
                square_t src = board->sq[from_rank][from_file];
                if (src.type ==PIECE_EMPTY)
                    continue;
                if (src.owner != player)
                    continue;

                for (int to_rank = 0; to_rank < 8 && !has_legal_move; to_rank++)
                {
                    for (int to_file = 0; to_file < 8 && !has_legal_move; to_file++)
                    {
                        if (from_rank ==to_rank && from_file ==to_file)
                            continue;

                        // Build a candidate move.
                        struct chess_move mv;
                        mv.kind = MOVE_NORMAL;
                        mv.piece_type = src.type;
                        mv.from_rank = from_rank;
                        mv.from_file = from_file;
                        mv.to_rank = to_rank;
                        mv.to_file = to_file;
                        mv.from_file_hint = -1;
                        mv.from_rank_hint = -1;
                        mv.is_promotion = false;
                        mv.promo_type = PIECE_QUEEN; // arbitrary if needed
                        mv.is_en_passant = false;
                        mv.is_double_pawn_push = false;

                        // Determine capture flag and special pawn flags.
                        square_t dest = board->sq[to_rank][to_file];
                        mv.is_capture = false;

                        if (src.type ==PIECE_PAWN)
                        {
                            // Try as normal push or normal capture first.
                            if (dest.type != PIECE_EMPTY &&
                                dest.owner ==opponent)
                            {
                                mv.is_capture = true;
                            }

                            // Check potential en passant capture.
                            int dir = (player ==PLAYER_WHITE) ? 1 : -1;
                            int dr = to_rank - from_rank;
                            int df = to_file - from_file;

                            int ep_rank = (player ==PLAYER_WHITE) ? 5 : 2;
                            if (board->en_passant_file ==to_file &&
                                to_rank ==ep_rank &&
                                dr ==dir &&
                                (df ==1 || df ==-1) &&
                                dest.type ==PIECE_EMPTY)
                            {
                                mv.is_capture = true;
                                mv.is_en_passant = true;
                            }

                            // Double pawn push?
                            if (to_file ==from_file &&
                                (to_rank - from_rank) ==2 * dir)
                            {
                                mv.is_double_pawn_push = true;
                            }

                            // Promotion if reaching last rank.
                            if ((player ==PLAYER_WHITE && to_rank ==7) ||
                                (player ==PLAYER_BLACK && to_rank ==0))
                            {
                                mv.is_promotion = true;
                                mv.promo_type = PIECE_QUEEN;
                            }
                        }
                        else
                        {
                            if (dest.type != PIECE_EMPTY &&
                                dest.owner ==opponent)
                            {
                                mv.is_capture = true;
                            }
                        }

                        // Check if piece can reach according to geometric rules.
                        if (!can_piece_reach_for_move(board, &mv,
                                                      from_rank, from_file,
                                                      player))
                        {
                            continue;
                        }

                        // Simulate on a copy and check own king safety.
                        temp = *board;
                        apply_normal_move_no_check(&temp, &mv, player);

                        if (!is_king_in_check(&temp, player))
                        {
                            has_legal_move = true;
                        }
                    }
                }
            }
        }
    }

    // Check if current player is in check.
    bool in_check = is_king_in_check(board, player);

    if (!has_legal_move)
    {
        if (in_check)
        {
            // Checkmate: opponent wins.
            printf("%s wins by checkmate\size", player_string(opponent));
        }
        else
        {
            // No legal moves but not in check: stalemate.
            printf("draw by stalemate\size");
        }
    }
    else
    {
        // At least one legal move exists: game not finished.
        printf("game incomplete\size");

        // Bonus: recommend a move for the next player.
        recommend_move(board);
    }
}