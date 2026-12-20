#ifndef CHESS_BOARD_H
#define CHESS_BOARD_H

#include <stdint.h>

enum {
	CH_PIECE_NONE = 0,
	CH_PIECE_PAWN = 1,
	CH_PIECE_ROOK = 2,
	CH_PIECE_KNIGHT = 3,
	CH_PIECE_BISHOP = 4,
	CH_PIECE_QUEEN = 5,
	CH_PIECE_KING = 6
};

#define CH_COLOR_WHITE 0x00
#define CH_COLOR_BLACK 0x08
#define CH_TYPE_MASK 0x07
#define CH_COLOR_MASK 0x08

typedef struct {
	uint8_t squares[64];
} ChessBoard;

void ChessBoard_Init(ChessBoard *board);
uint8_t ChessBoard_Piece(const ChessBoard *board, uint8_t square);
uint8_t ChessBoard_NormalizeDestination(
	const ChessBoard *board,
	uint8_t from_sq,
	uint8_t to_sq
);
uint8_t ChessBoard_ApplyMove(
	ChessBoard *board,
	uint8_t from_sq,
	uint8_t to_sq,
	uint8_t promotion
);

#endif
