/* Previous source-equivalent input handling, retained as a regression oracle. */
static BARB_NOINLINE void ReferencePollPlayerA(BarbarianState *g, u16 pad){
	g->x1 = 7;
	g->y1 = 7;
	g->levier1 = 5;

	if(g->demo == 0){
		if(pad & BARB_PAD_UP)
			g->y1--;
		if(pad & BARB_PAD_DOWN)
			g->y1++;
		if(pad & BARB_PAD_LEFT)
			g->x1--;
		if(pad & BARB_PAD_RIGHT)
			g->x1++;

		g->attaqueA = 0;
		if(pad & BARB_PAD_ATTACK)
			g->attaqueA = 1;

		if(g->y1 > 9)
			g->y1 = 9;
		if(g->y1 < 5)
			g->y1 = 5;
		if(g->x1 > 9)
			g->x1 = 9;
		if(g->x1 < 5)
			g->x1 = 5;

		if(g->sens == 6){
			if(g->x1 == 6 && g->y1 == 6)
				g->levier1 = 1;
			if(g->x1 == 8 && g->y1 == 6)
				g->levier1 = 3;
			if(g->x1 == 6 && g->y1 == 8)
				g->levier1 = 7;
			if(g->x1 == 8 && g->y1 == 8)
				g->levier1 = 9;
			if(g->x1 == 6 && g->y1 == 7)
				g->levier1 = 4;
			if(g->x1 == 8 && g->y1 == 7)
				g->levier1 = 6;
			if(g->x1 == 7 && g->y1 >= 8)
				g->levier1 = 2;
			if(g->x1 == 7 && g->y1 == 6)
				g->levier1 = 8;
		}
	}

	if(g->sens == 9){
		if(g->x1 <= 6 && g->y1 <= 6)
			g->levier1 = 3;
		if(g->x1 >= 8 && g->y1 <= 6)
			g->levier1 = 1;
		if(g->x1 <= 6 && g->y1 >= 8)
			g->levier1 = 9;
		if(g->x1 >= 8 && g->y1 >= 8)
			g->levier1 = 7;
		if(g->x1 <= 6 && g->y1 == 7)
			g->levier1 = 4;
		if(g->x1 >= 8 && g->y1 == 7)
			g->levier1 = 6;
		if(g->x1 == 7 && g->y1 >= 8)
			g->levier1 = 2;
		if(g->x1 == 7 && g->y1 <= 6)
			g->levier1 = 8;
	}
}

static BARB_NOINLINE void ReferencePollPlayerB(BarbarianState *g, u16 pad){
	g->x2 = 7;
	g->y2 = 7;
	g->levier2 = 5;

	if(g->partie == 2){
		if(pad & BARB_PAD_UP)
			g->y2--;
		if(pad & BARB_PAD_DOWN)
			g->y2++;
		if(pad & BARB_PAD_LEFT)
			g->x2--;
		if(pad & BARB_PAD_RIGHT)
			g->x2++;

		g->attaqueB = 0;
		if(pad & BARB_PAD_ATTACK)
			g->attaqueB = 1;

		if(g->y2 > 9)
			g->y2 = 9;
		if(g->y2 < 5)
			g->y2 = 5;
		if(g->x2 > 9)
			g->x2 = 9;
		if(g->x2 < 5)
			g->x2 = 5;

		if(g->sens == 6){
			if(g->x2 <= 6 && g->y2 <= 6)
				g->levier2 = 1;
			if(g->x2 >= 8 && g->y2 <= 6)
				g->levier2 = 3;
			if(g->x2 <= 6 && g->y2 >= 8)
				g->levier2 = 7;
			if(g->x2 >= 8 && g->y2 >= 8)
				g->levier2 = 9;
			if(g->x2 <= 6 && g->y2 == 7)
				g->levier2 = 4;
			if(g->x2 >= 8 && g->y2 == 7)
				g->levier2 = 6;
			if(g->x2 == 7 && g->y2 >= 8)
				g->levier2 = 8;
			if(g->x2 == 7 && g->y2 <= 6)
				g->levier2 = 2;
		}

		if(g->sens == 9){
			if(g->x2 <= 6 && g->y2 <= 6)
				g->levier2 = 1;
			if(g->x2 >= 8 && g->y2 <= 6)
				g->levier2 = 3;
			if(g->x2 <= 6 && g->y2 >= 8)
				g->levier2 = 7;
			if(g->x2 >= 8 && g->y2 >= 8)
				g->levier2 = 9;
			if(g->x2 <= 6 && g->y2 == 7)
				g->levier2 = 4;
			if(g->x2 >= 8 && g->y2 == 7)
				g->levier2 = 6;
			if(g->x2 == 7 && g->y2 >= 8)
				g->levier2 = 8;
			if(g->x2 == 7 && g->y2 <= 6)
				g->levier2 = 2;
		}
	}
}


