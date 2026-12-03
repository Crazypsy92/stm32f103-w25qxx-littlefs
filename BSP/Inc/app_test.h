/**
 * @file app_test.h
 * @brief 应用层测试与菜单交互模块接口（裸机版）
 * @details 集成 LittleFS 文件系统、EC11 旋转编码器与 free_menu 多级菜单。
 * @version 3.0 (LittleFS + free_menu + EC11)
 */

#ifndef __APP_TEST_H_
#define __APP_TEST_H_

/**
 * @brief 初始化 LittleFS、OLED 菜单 HAL 与多级菜单结构
 */
void AppTest_Init(void);

/**
 * @brief 非阻塞周期任务：按键/编码器扫描、菜单事件分发与局部刷新
 */
void AppTest_Task(void);

#endif /* __APP_TEST_H_ */
