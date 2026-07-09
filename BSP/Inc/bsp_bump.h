#ifndef __BSP_BUMP_H
#define __BSP_BUMP_H


typedef enum {
    BUMP_OFF = 0,
    BUMP_ON = 1
} BUMP_State_t;

extern BUMP_State_t BUMP_State; // 水泵状态变量

void Bump_On(void);
void Bump_Off(void);
void Bump_Init(void);

#endif /* __BSP_BUMP_H */
