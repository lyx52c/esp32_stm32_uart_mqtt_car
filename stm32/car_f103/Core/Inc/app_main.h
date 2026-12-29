#ifndef __APP_MAIN_H__
#define __APP_MAIN_H__

/* 应用层入口：统一初始化顺序与主循环调度
 * main() 里只需要：BootLog_Init(); App_Init(); while(1){ App_Loop(); }
 */
void App_Init(void);
void App_Loop(void);

#endif /* __APP_MAIN_H__ */
