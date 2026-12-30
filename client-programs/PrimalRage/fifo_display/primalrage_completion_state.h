/* These counters occupy existing pre-palette alignment space and participate
 * in rollback. Graphic banks change only at a committed match transition. */
typedef struct __attribute__((packed)){int16_t x;uint8_t mask,phase,age,type;} PrimalTribe;
static PrimalTribe primal_tribes[2] __attribute__((section(".bss.primal_state")))={{0}};
static uint8_t primal_eat_target[2] __attribute__((section(".bss.primal_state")))={0};
static uint8_t primal_finish[3] __attribute__((section(".bss.primal_state")))={0};
#define PRIMAL_FINISH_WINDOW 1
#define PRIMAL_FINISH_LOAD 2
#define PRIMAL_FINISH_PLAY 3
#define PRIMAL_FINISH_DONE 4
static uint8_t PrimalEatBegin(uint8_t i);
static uint8_t PrimalFinishBegin(uint8_t i,uint8_t native);
static uint8_t PrimalEndStep(uint16_t p0,uint16_t p1);
static void PrimalWorldStep(void);
static uint8_t PrimalFollowers(uint8_t i,PrimalEffect *out);
