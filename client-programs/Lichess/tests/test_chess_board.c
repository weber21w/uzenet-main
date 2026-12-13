#include <assert.h>
#include <stdio.h>

#include "../ChessBoard.h"

int main(void) {
	ChessBoard board;

	ChessBoard_Init(&board);
	assert(ChessBoard_Piece(&board, 4) == CH_PIECE_KING);
	assert(ChessBoard_Piece(&board, 12) == CH_PIECE_PAWN);
	assert(ChessBoard_Piece(&board, 52)
		== (CH_PIECE_PAWN | CH_COLOR_BLACK));

	assert(ChessBoard_ApplyMove(&board, 12, 28, 0));
	assert(ChessBoard_Piece(&board, 12) == CH_PIECE_NONE);
	assert(ChessBoard_Piece(&board, 28) == CH_PIECE_PAWN);

	ChessBoard_Init(&board);
	board.squares[28] = CH_PIECE_PAWN;
	board.squares[35] = CH_PIECE_PAWN | CH_COLOR_BLACK;
	board.squares[36] = CH_PIECE_NONE;
	assert(ChessBoard_ApplyMove(&board, 35, 44, 0));
	assert(ChessBoard_ApplyMove(&board, 28, 43, 0));
	assert(ChessBoard_Piece(&board, 35) == CH_PIECE_NONE);
	assert(ChessBoard_Piece(&board, 43) == CH_PIECE_PAWN);

	ChessBoard_Init(&board);
	board.squares[5] = CH_PIECE_NONE;
	board.squares[6] = CH_PIECE_NONE;
	assert(ChessBoard_ApplyMove(&board, 4, 6, 0));
	assert(ChessBoard_Piece(&board, 6) == CH_PIECE_KING);
	assert(ChessBoard_Piece(&board, 5) == CH_PIECE_ROOK);
	assert(ChessBoard_Piece(&board, 7) == CH_PIECE_NONE);
	/* Both colors and both wings use king-to-rook UCI in API streams. */
	for (uint8_t side = 0; side < 2; ++side) {
		for (uint8_t wing = 0; wing < 2; ++wing) {
			uint8_t rank = side ? 56 : 0;
			uint8_t color = side ? CH_COLOR_BLACK : CH_COLOR_WHITE;
			uint8_t king_to = rank + (wing ? 6 : 2);
			uint8_t rook_from = rank + (wing ? 7 : 0);
			uint8_t rook_to = rank + (wing ? 5 : 3);
			ChessBoard_Init(&board);
			for (uint8_t file = 1; file < 7; ++file) {
				if (file != 4) board.squares[rank + file] = CH_PIECE_NONE;
			}
			assert(ChessBoard_NormalizeDestination(&board, rank + 4, rook_from) == king_to);
			assert(ChessBoard_ApplyMove(&board, rank + 4, rook_from, 0));
			assert(ChessBoard_Piece(&board, king_to) == (CH_PIECE_KING | color));
			assert(ChessBoard_Piece(&board, rook_to) == (CH_PIECE_ROOK | color));
			assert(ChessBoard_Piece(&board, rook_from) == CH_PIECE_NONE);
		}
	}
	ChessBoard_Init(&board);
	board.squares[4] = CH_PIECE_QUEEN;
	assert(ChessBoard_NormalizeDestination(&board, 4, 7) == 7);
	board.squares[4] = CH_PIECE_ROOK;
	assert(ChessBoard_NormalizeDestination(&board, 4, 7) == 7);

	ChessBoard_Init(&board);
	board.squares[48] = CH_PIECE_PAWN;
	board.squares[56] = CH_PIECE_NONE;
	assert(ChessBoard_ApplyMove(&board, 48, 56, 4));
	assert(ChessBoard_Piece(&board, 56) == CH_PIECE_KNIGHT);

	puts("PASS: initial board, ordinary move, en passant, castling, promotion");
	return 0;
}
