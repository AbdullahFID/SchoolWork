#include "parser.h"
#include <stdio.h>   // getc, ungetc
#include "panic.h"

// Helper: check if a char is file letter.
static bool is_file_char(int c)
{
    return (c >= 'a' && c <= 'h');
}

// Helper: check if a char is rank digit.
static bool is_rank_char(int c)
{
    return (c >= '1' && c <= '8');
}

bool parse_move(struct chess_move *move)
{
    int c;

    // Read first non-space character.
    do
    {
        c = getc(stdin);
    } while (c == ' ');

    // End of input: newline or EOF.
    if (c == '\n' || c == '\r' || c == EOF)
        return false;

    // Set default fields.
    move->piece_type = PIECE_PAWN; // default is pawn
    move->is_capture = false;
    move->kind = MOVE_NORMAL;
    move->is_promotion = false;
    move->promo_type = PIECE_QUEEN;  // arbitrary default if used
    move->from_file_hint = -1;
    move->from_rank_hint = -1;
    move->from_rank = -1;
    move->from_file = -1;
    move->to_rank = -1;
    move->to_file = -1;
    move->is_en_passant = false;
    move->is_double_pawn_push = false;

    // -------------------------
    // Step 1: castling notation
    // -------------------------
    if (c == 'O')
    {
        // Expect O-O or O-O-O
        int d = getc(stdin);
        if (d != '-')
            panicf("parse error at character '%c'\n", d);
        d = getc(stdin);
        if (d != 'O')
            panicf("parse error at character '%c'\n", d);

        // Look ahead for "-O" (long castle) or delimiter.
        int e = getc(stdin);
        if (e == '-')
        {
            // Expect another 'O'
            int f = getc(stdin);
            if (f != 'O')
                panicf("parse error at character '%c'\n", f);
            move->kind = MOVE_CASTLE_Q;
        }
        else
        {
            // Just O-O, put back the extra char we read.
            ungetc(e, stdin);
            move->kind = MOVE_CASTLE_K;
        }

        // For castling, we don't need to fill to_rank/to_file here;
        // board_complete_move uses kind + board state.
        return true;
    }

    // -------------------------
    // Step 2: piece letter or pawn
    // -------------------------
    // If c is uppercase piece letter, set piece_type and read next char.
    if (c == 'K')
    {
        move->piece_type = PIECE_KING;
        c = getc(stdin);
    }
    else if (c == 'Q')
    {
        move->piece_type = PIECE_QUEEN;
        c = getc(stdin);
    }
    else if (c == 'R')
    {
        move->piece_type = PIECE_ROOK;
        c = getc(stdin);
    }
    else if (c == 'B')
    {
        move->piece_type = PIECE_BISHOP;
        c = getc(stdin);
    }
    else if (c == 'N')
    {
        move->piece_type = PIECE_KNIGHT;
        c = getc(stdin);
    }
    else
    {
        // Pawn move: treat c as first char of the rest (usually file).
        move->piece_type = PIECE_PAWN;
        // c already holds that first char; do not read again yet.
    }

    // -------------------------
    // Step 3: parse file/rank, capture, hints, destination
    // This handles forms like:
    //   e4, exd5, Nf3, Nbd7, Qh4, Rxa8, etc.
    // Rank-based disambiguation (N5f3) is not fully supported; it will
    // produce a parse error if encountered.
    // -------------------------

    int first_file = -1, first_rank = -1;
    int second_file = -1, second_rank = -1;

    // Try to read a file letter.
    if (is_file_char(c))
    {
        first_file = c - 'a';
        c = getc(stdin);
    }

    // Optional capture marker directly after first file (e.g., exd5).
    if (c == 'x')
    {
        move->is_capture = true;
        c = getc(stdin);
    }

    // Try to read a rank digit.
    if (is_rank_char(c))
    {
        first_rank = c - '1';
        c = getc(stdin);
    }

    // At this point, we have possibly:
    //   - first_file (maybe destination file or file hint)
    //   - first_rank (maybe destination rank or rank hint)
    //   - c now starts the next part of notation.

    // At this point, we have possibly:
//   - first_file (maybe destination file or file hint)
//   - first_rank (maybe destination rank or rank hint)
//   - c now starts the next part of notation.

if (is_file_char(c))
{
    // If we see another file letter...
    if (first_file != -1)
    {
        // We had file + (maybe rank) + file, so first file is hint
        // Example: Nbdxe7 → from_file_hint='b', destination='e7'
        move->from_file_hint = first_file;
        second_file = c - 'a';
        c = getc(stdin);

        if (c == 'x')
        {
            move->is_capture = true;
            c = getc(stdin);
        }

        if (!is_rank_char(c))
        {
            panicf("parse error at character '%c'\n", c);
        }
        second_rank = c - '1';
        c = getc(stdin);

        move->to_file = second_file;
        move->to_rank = second_rank;
    }
    else if (first_rank != -1)
    {
        // We had rank + file (like R1a4), so first rank is hint
        // Example: R1a4 → from_rank_hint='1', need to read destination rank
        move->from_rank_hint = first_rank;
        move->to_file = c - 'a';
        c = getc(stdin);

        if (c == 'x')
        {
            move->is_capture = true;
            c = getc(stdin);
        }

        if (!is_rank_char(c))
        {
            panicf("parse error at character '%c'\n", c);
        }
        move->to_rank = c - '1';
        c = getc(stdin);
    }
    else
    {
        // Just a file letter with no prior context - parse error
        panicf("parse error at character '%c'\n", c);
    }
}
else if (is_rank_char(c))
{
    // We see a rank digit, but already have first_rank
    // This would be something like "R12" which doesn't make sense
    if (first_rank != -1)
    {
        panicf("parse error at character '%c'\n", c);
    }
    
    // We must have first_file set (like "e4" for pawn)
    if (first_file == -1)
    {
        panicf("parse error at character '%c'\n", c);
    }
    
    // Treat first_file + this rank as destination
    move->to_file = first_file;
    move->to_rank = c - '1';
    c = getc(stdin);
}
else
{
    // No more file letters or rank digits. The first file/rank pair
    // must be the destination.
    if (first_file == -1 || first_rank == -1)
    {
        panicf("parse error at character '%c'\n", c);
    }
    move->to_file = first_file;
    move->to_rank = first_rank;
    // c currently holds the next character after the destination.
}

    // -------------------------
    // Step 4: optional promotion
    // -------------------------
    if (c == '=')
    {
        move->is_promotion = true;
        c = getc(stdin);

        if (c == 'Q')
            move->promo_type = PIECE_QUEEN;
        else if (c == 'R')
            move->promo_type = PIECE_ROOK;
        else if (c == 'B')
            move->promo_type = PIECE_BISHOP;
        else if (c == 'N')
            move->promo_type = PIECE_KNIGHT;
        else
            panicf("parse error at character '%c'\n", c);

        // Read next character after promotion piece.
        c = getc(stdin);
    }

    // -------------------------
    // Step 5: delimiter after move
    // -------------------------
    // After the move, we expect either:
    //   - space (next move on same line)
    //   - newline (end of input)
    //   - carriage return
    //   - EOF (end of file)
    if (c != ' ' && c != '\n' && c != '\r' && c != EOF)
    {
        panicf("parse error at character '%c'\n", c);
    }

    return true;
}