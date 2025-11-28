#ifndef APSC143__BOARD_H
#define APSC143__BOARD_H

#include <stdbool.h>  // for bool

// -------------------------
// Player and piece types
// -------------------------

enum chess_player
{
    PLAYER_WHITE,
    PLAYER_BLACK,
};

// Gets a lowercase string denoting the player.
const char *player_string(enum chess_player player);

enum chess_piece
{
    // Special value to mark an empty square
    PIECE_EMPTY = -1,

    PIECE_PAWN = 0,
    PIECE_KNIGHT,
    PIECE_BISHOP,
    PIECE_ROOK,
    PIECE_QUEEN,
    PIECE_KING,
};

// Gets a lowercase string denoting the piece type.
const char *piece_string(enum chess_piece piece);

// -------------------------
// Helper types
// -------------------------

// 2D position using 0-7 for both rank and file.
typedef struct
{
    int rank;  // 0-7, maps to ranks 1-8
    int file;  // 0-7, maps to files a-h
} pos2d;

// One square on the board: piece type and owner.
// owner is only meaningful if type != PIECE_EMPTY.
typedef struct
{
    enum chess_piece type;
    enum chess_player owner;
} square_t;

// Kind of move: normal or castling.
typedef enum
{
    MOVE_NORMAL,
    MOVE_CASTLE_K,   // Kingside castling (O-O)
    MOVE_CASTLE_Q    // Queenside castling (O-O-O)
} move_kind;

// -------------------------
// Board and move structures
// -------------------------

struct chess_board
{
    // Whose turn it is to move.
    enum chess_player next_move_player;

    // The 8x8 board: sq[rank][file].
    square_t sq[8][8];

    // King positions for quick check detection.
    pos2d white_king_pos;
    pos2d black_king_pos;

    // Castling rights.
    bool w_can_castle_k;   // White kingside
    bool w_can_castle_q;   // White queenside
    bool b_can_castle_k;   // Black kingside
    bool b_can_castle_q;   // Black queenside

    // En passant file (0-7) or -1 if no en passant is available.
    int en_passant_file;
};

struct chess_move
{
    // ===== PARSER FILLS THESE FIELDS =====

    // Which piece is moving; PAWN if no piece letter was given.
    enum chess_piece piece_type;

    // Destination square.
    int to_rank;   // 0-7
    int to_file;   // 0-7

    // Was the move written as a capture (contains 'x')?
    bool is_capture;

    // Move kind: normal or castling.
    move_kind kind;

    // Promotion information (for pawn promotions).
    bool is_promotion;          // true if "=X" present
    enum chess_piece promo_type; // promotion piece (Q, R, B, N) if is_promotion

    // Optional disambiguation from notation (e.g., Nbd7 or N5f3).
    // -1 means "not specified".
    int from_file_hint;     // 0-7 or -1
    int from_rank_hint;     // 0-7 or -1

    // ===== COMPLETION FILLS THESE FIELDS =====

    // Resolved starting square for the move.
    int from_rank;          // 0-7
    int from_file;          // 0-7

    // Special move flags determined from board + move:
    bool is_en_passant;     // true if pawn capture is en passant
    bool is_double_pawn_push; // true if pawn moved two squares forward
};

// -------------------------
// Board-related functions
// -------------------------

// Initializes the state of the board for a new chess game.
void board_initialize(struct chess_board *board);

// Determine which piece is moving, and complete the move data accordingly.
// Panics if there is no piece which can make the specified move, or if there
// are multiple possible pieces.
void board_complete_move(const struct chess_board *board, struct chess_move *move);

// Apply move to the board. The move must already be complete, i.e., the initial
// square must be known. Panics if the move is not legal in the current board
// position.
void board_apply_move(struct chess_board *board, const struct chess_move *move);

// Classify the state of the board, printing one of the following:
// - game incomplete
// - white wins by checkmate
// - black wins by checkmate
// - draw by stalemate
// If game incomplete, also prints a suggested move (bonus feature).
void board_summarize(const struct chess_board *board);

#endif