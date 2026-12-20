#include "ChessBoard.h"

void ChessBoard_Init(ChessBoard *board) {
	uint8_t i;
	for (i = 0; i < 64; ++i) {
		board->squares[i] = CH_PIECE_NONE;
	}
	for (i = 0; i < 8; ++i) {
		uint8_t type;
		if (i == 0 || i == 7) {
			type = CH_PIECE_ROOK;
		} else if (i == 1 || i == 6) {
			type = CH_PIECE_KNIGHT;
		} else if (i == 2 || i == 5) {
			type = CH_PIECE_BISHOP;
		} else if (i == 3) {
			type = CH_PIECE_QUEEN;
		} else {
			type = CH_PIECE_KING;
		}
		board->squares[i] = type | CH_COLOR_WHITE;
		board->squares[8 + i] = CH_PIECE_PAWN | CH_COLOR_WHITE;
		board->squares[48 + i] = CH_PIECE_PAWN | CH_COLOR_BLACK;
		board->squares[56 + i] = type | CH_COLOR_BLACK;
	}
}

uint8_t ChessBoard_Piece(const ChessBoard *board, uint8_t square) {
	if (square >= 64) {
		return CH_PIECE_NONE;
	}
	return board->squares[square];
}

static uint8_t promoted_type(uint8_t promotion) {
	switch (promotion) {
	case 2:
		return CH_PIECE_ROOK;
	case 3:
		return CH_PIECE_BISHOP;
	case 4:
		return CH_PIECE_KNIGHT;
	case 1:
	default:
		return CH_PIECE_QUEEN;
	}
}

uint8_t ChessBoard_NormalizeDestination(
	const ChessBoard *board,
	uint8_t from_sq,
	uint8_t to_sq
) {
	uint8_t king = ChessBoard_Piece(board, from_sq);
	uint8_t rook = ChessBoard_Piece(board, to_sq);
	if ((king & CH_TYPE_MASK) == CH_PIECE_KING
		&& (rook & CH_TYPE_MASK) == CH_PIECE_ROOK
		&& (king & CH_COLOR_MASK) == (rook & CH_COLOR_MASK)) {
		/* Lichess streams castling as king-to-rook UCI coordinates. */
		if ((from_sq == 4 && to_sq == 7)
			|| (from_sq == 60 && to_sq == 63)) {
			return from_sq + 2;
		}
		if ((from_sq == 4 && to_sq == 0)
			|| (from_sq == 60 && to_sq == 56)) {
			return from_sq - 2;
		}
	}
	return to_sq;
}

uint8_t ChessBoard_ApplyMove(
	ChessBoard *board,
	uint8_t from_sq,
	uint8_t to_sq,
	uint8_t promotion
) {
	uint8_t piece;
	uint8_t type;
	uint8_t color;
	uint8_t from_file;
	uint8_t to_file;

	if (from_sq >= 64 || to_sq >= 64) {
		return 0;
	}
	to_sq = ChessBoard_NormalizeDestination(board, from_sq, to_sq);
	piece = board->squares[from_sq];
	if (piece == CH_PIECE_NONE) {
		return 0;
	}
	type = piece & CH_TYPE_MASK;
	color = piece & CH_COLOR_MASK;
	from_file = from_sq & 7;
	to_file = to_sq & 7;

	/* En passant: a diagonal pawn move to an empty destination. */
	if (type == CH_PIECE_PAWN && from_file != to_file
		&& board->squares[to_sq] == CH_PIECE_NONE) {
		uint8_t captured_sq = color == CH_COLOR_WHITE
			? (uint8_t)(to_sq - 8)
			: (uint8_t)(to_sq + 8);
		board->squares[captured_sq] = CH_PIECE_NONE;
	}

	/* Castling moves the rook at the same time as the king. */
	if (type == CH_PIECE_KING) {
		if (from_sq == 4 && to_sq == 6) {
			board->squares[5] = board->squares[7];
			board->squares[7] = CH_PIECE_NONE;
		} else if (from_sq == 4 && to_sq == 2) {
			board->squares[3] = board->squares[0];
			board->squares[0] = CH_PIECE_NONE;
		} else if (from_sq == 60 && to_sq == 62) {
			board->squares[61] = board->squares[63];
			board->squares[63] = CH_PIECE_NONE;
		} else if (from_sq == 60 && to_sq == 58) {
			board->squares[59] = board->squares[56];
			board->squares[56] = CH_PIECE_NONE;
		}
	}

	board->squares[from_sq] = CH_PIECE_NONE;
	if (type == CH_PIECE_PAWN && promotion != 0) {
		piece = promoted_type(promotion) | color;
	}
	board->squares[to_sq] = piece;
	return 1;
}
