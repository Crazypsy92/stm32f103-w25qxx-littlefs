/**
 * @file app_test.c
 * @brief 应用层测试与菜单交互模块实现（LittleFS + free_menu + EC11）
 * @details
 *   - 旋转 EC11：上下滚动菜单项 / 调节参数
 *   - EC11 单击 或 KEY1 单击：进入子菜单 / 执行动作 / 确认
 *   - EC11 长按 或 KEY2 单击：返回上一级菜单 / 退出编辑
 * @version 3.0 (LittleFS)
 */

#include "app_test.h"
#include "bsp_includes.h"

/* ===================== 状态缓存与显示文本 ===================== */

static char s_lfs_status_str[16] = "IDLE";
static char s_flash_id_str[16]   = "----";
static char s_flash_cap_str[16]  = "0MB";
static bool s_led_on             = false;

static uint32_t s_last_key_tick = 0;
static uint32_t s_last_run_tick = 0;

static uint8_t s_last_c1 = 0, s_last_c2 = 0, s_last_ce = 0;
static uint8_t s_last_le = 0;

/* ===================== 菜单对象声明 ===================== */

static Menu s_main_menu;
static Menu s_lfs_menu;
static Menu s_flash_menu;
static Menu s_sys_menu;

/* ===================== 内部辅助函数 ===================== */

static void app_sync_flash_info(void)
{
    uint32_t cap_mb = g_flash.capacity / (1024UL * 1024UL);
    snprintf(s_flash_id_str, sizeof(s_flash_id_str), "0x%04X", g_flash.id);
    if (cap_mb > 0UL) {
        snprintf(s_flash_cap_str, sizeof(s_flash_cap_str), "%luMB", (unsigned long)cap_mb);
    } else if (g_flash.capacity > 0UL) {
        snprintf(s_flash_cap_str, sizeof(s_flash_cap_str), "%luKB", (unsigned long)(g_flash.capacity / 1024UL));
    } else {
        snprintf(s_flash_cap_str, sizeof(s_flash_cap_str), "UNKNOWN");
    }
}

static void app_set_lfs_status(const char *title, const char *msg)
{
    snprintf(s_lfs_status_str, sizeof(s_lfs_status_str), "%s", msg);

    /* 在屏幕中央弹出操作结果框，确保滚动到任意位置都能看到反馈 */
    OLED_Clear(&g_oled);
    OLED_DrawRectangle(&g_oled, 2, 6, 124, 52, OLED_UNFILLED);
    OLED_ShowString(&g_oled, 8, 12, (char *)title, OLED_8X16);
    OLED_ShowString(&g_oled, 8, 34, (char *)s_lfs_status_str, OLED_8X16);
    OLED_Update(&g_oled);
    Delay_ms(900);

    menu_hal_init();
    menu_mark_dirty();
}

/* ===================== 菜单动作与数据回调 ===================== */

static void act_lfs_init(void)
{
    int err = LFS_Init();
    if (err == 0) {
        app_set_lfs_status("Mount/Init", "MOUNT OK");
    } else {
        char msg[16];
        snprintf(msg, sizeof(msg), "ERR:%d", err);
        app_set_lfs_status("Mount/Init", msg);
    }
}

static void act_lfs_selftest(void)
{
    if (!LFS_IsMounted() && LFS_Init() != 0) {
        app_set_lfs_status("Self Test", "NO MOUNT");
        return;
    }
    int err = LFS_SelfTest();
    if (err == 0) {
        app_set_lfs_status("Self Test", "TEST OK");
    } else {
        char msg[16];
        snprintf(msg, sizeof(msg), "TEST:%d", err);
        app_set_lfs_status("Self Test", msg);
    }
}

static void act_lfs_write(void)
{
    static uint32_t s_cnt = 0;
    char buf[32];
    char msg[16];

    if (!LFS_IsMounted() && LFS_Init() != 0) {
        app_set_lfs_status("Write Demo", "NO MOUNT");
        return;
    }
    s_cnt++;
    int n = snprintf(buf, sizeof(buf), "LFS-CNT:%lu", (unsigned long)s_cnt);
    int err = LFS_WriteFile("/demo.txt", buf, (uint32_t)n);
    if (err == 0) {
        snprintf(msg, sizeof(msg), "OK: WR#%lu", (unsigned long)s_cnt);
        app_set_lfs_status("Write Demo", msg);
    } else {
        snprintf(msg, sizeof(msg), "WR ERR:%d", err);
        app_set_lfs_status("Write Demo", msg);
    }
}

static void act_lfs_read(void)
{
    char buf[16] = {0};
    uint32_t rd_len = 0;

    if (!LFS_IsMounted() && LFS_Init() != 0) {
        app_set_lfs_status("Read Demo", "NO MOUNT");
        return;
    }
    int err = LFS_ReadFile("/demo.txt", buf, sizeof(buf) - 1U, &rd_len);
    if (err == 0) {
        buf[rd_len] = '\0';
        app_set_lfs_status("Read Demo", buf);
    } else {
        char msg[16];
        snprintf(msg, sizeof(msg), "RD ERR:%d", err);
        app_set_lfs_status("Read Demo", msg);
    }
}

static void act_lfs_delete(void)
{
    if (!LFS_IsMounted() && LFS_Init() != 0) {
        app_set_lfs_status("Delete Demo", "NO MOUNT");
        return;
    }
    int err = LFS_Delete("/demo.txt");
    if (err == 0) {
        app_set_lfs_status("Delete Demo", "DEL OK");
    } else {
        char msg[16];
        snprintf(msg, sizeof(msg), "DEL ERR:%d", err);
        app_set_lfs_status("Delete Demo", msg);
    }
}

static void act_lfs_format(void)
{
    int err = LFS_Format();
    if (err == 0) {
        app_set_lfs_status("Format FS", "FMT OK");
    } else {
        char msg[16];
        snprintf(msg, sizeof(msg), "FMT ERR:%d", err);
        app_set_lfs_status("Format FS", msg);
    }
}

static int32_t get_lfs_used(void)
{
    return LFS_GetUsedBlocks();
}

static int32_t get_lfs_total(void)
{
    return (int32_t)LFS_GetTotalBlocks();
}

static void act_flash_refresh(void)
{
    W25QXX_RefreshID(&g_flash);
    app_sync_flash_info();
    menu_mark_dirty();
}

static int32_t get_uptime_sec(void)
{
    return (int32_t)(GetTick_ms() / 1000UL);
}

static void on_led_toggle(bool val)
{
    if (val) {
        LL_GPIO_ResetOutputPin(led_GPIO_Port, led_Pin);
    } else {
        LL_GPIO_SetOutputPin(led_GPIO_Port, led_Pin);
    }
}

static int32_t get_ec11_steps(void)
{
    return EC11_GetSteps();
}

static void act_ec11_reset(void)
{
    EC11_Reset();
    menu_mark_dirty();
}

/* ===================== 声明式菜单项定义 ===================== */

static MenuItem s_main_items[] = {
    MENU_TITLE_ITEM("LittleFS Menu"),
    MENU_SUBMENU_ITEM("LittleFS",   &s_lfs_menu),
    MENU_SUBMENU_ITEM("Flash Info", &s_flash_menu),
    MENU_SUBMENU_ITEM("System",     &s_sys_menu),
    MENU_END_ITEM()
};

static MenuItem s_lfs_items[] = {
    MENU_TITLE_ITEM("LittleFS"),
    MENU_TEXT_ITEM("Status",     s_lfs_status_str),
    MENU_VALUE_ITEM("Used Blk",  get_lfs_used, "", NULL),
    MENU_ACTION_ITEM("Self Test", act_lfs_selftest),
    MENU_ACTION_ITEM("Write Demo",  act_lfs_write),
    MENU_ACTION_ITEM("Read Demo",   act_lfs_read),
    MENU_ACTION_ITEM("Delete Demo", act_lfs_delete),
    MENU_ACTION_ITEM("Mount/Init",  act_lfs_init),
    MENU_ACTION_ITEM("Format FS",  act_lfs_format),
    MENU_END_ITEM()
};

static MenuItem s_flash_items[] = {
    MENU_TITLE_ITEM("Flash Info"),
    MENU_TEXT_ITEM("ID",          s_flash_id_str),
    MENU_TEXT_ITEM("Size",        s_flash_cap_str),
    MENU_VALUE_ITEM("Total Blk",  get_lfs_total, "", NULL),
    MENU_ACTION_ITEM("Refresh ID", act_flash_refresh),
    MENU_END_ITEM()
};

static MenuItem s_sys_items[] = {
    MENU_TITLE_ITEM("System"),
    MENU_VALUE_ITEM("Uptime",   get_uptime_sec, "s", NULL),
    MENU_TOGGLE_ITEM("LED",     &s_led_on, on_led_toggle),
    MENU_VALUE_ITEM("EC11 Pos", get_ec11_steps, "", act_ec11_reset),
    MENU_END_ITEM()
};

/* ===================== 输入处理 ===================== */

static void app_process_inputs(void)
{
    int32_t wheel = EC11_GetDiff();
    if (wheel != 0) {
        menu_event_wheel_focus((int)wheel);
    }

    uint8_t c1 = Key_GetClickCount(KEY_ID_1);
    uint8_t c2 = Key_GetClickCount(KEY_ID_2);
    uint8_t ce = Key_GetClickCount(KEY_ID_EC11);
    uint8_t le = Key_GetLongCount(KEY_ID_EC11);

    if (ce != s_last_ce) {
        s_last_ce = ce;
        menu_event_inject_focus(MENU_EVENT_ENTER);
    }
    if (le != s_last_le) {
        s_last_le = le;
        menu_event_inject_focus(MENU_EVENT_BACK);
    }
    if (c1 != s_last_c1) {
        s_last_c1 = c1;
        s_led_on  = !LL_GPIO_IsOutputPinSet(led_GPIO_Port, led_Pin);
        menu_event_inject_focus(MENU_EVENT_ENTER);
    }
    if (c2 != s_last_c2) {
        s_last_c2 = c2;
        s_led_on  = !LL_GPIO_IsOutputPinSet(led_GPIO_Port, led_Pin);
        menu_event_inject_focus(MENU_EVENT_BACK);
    }
}

/* ===================== 对外接口实现 ===================== */

void AppTest_Init(void)
{
    app_sync_flash_info();

    if (LFS_Init() == 0) {
        snprintf(s_lfs_status_str, sizeof(s_lfs_status_str), "MOUNT OK");
    } else {
        snprintf(s_lfs_status_str, sizeof(s_lfs_status_str), "MOUNT FAIL");
    }

    s_led_on = !LL_GPIO_IsOutputPinSet(led_GPIO_Port, led_Pin);

    menu_hal_init();
    menu_init_widgets(&s_main_menu,  s_main_items);
    menu_init_widgets(&s_lfs_menu,   s_lfs_items);
    menu_init_widgets(&s_flash_menu, s_flash_items);
    menu_init_widgets(&s_sys_menu,   s_sys_items);

    EC11_Reset();
    menu_set_focus(&s_main_menu);
    menu_render();
}

void AppTest_Task(void)
{
    uint32_t now = GetTick_ms();

    if (now - s_last_key_tick >= TICKS_INTERVAL) {
        s_last_key_tick = now;

        button_ticks();
        Key_ProcessEvents();
        app_process_inputs();

        if (menu_is_dirty()) {
            menu_render();
        }
    }

    if (now - s_last_run_tick >= 1000UL) {
        s_last_run_tick = now;
        if (menu_get_focus() == &s_sys_menu || menu_get_focus() == &s_lfs_menu) {
            menu_mark_dirty();
            menu_render();
        }
    }
}
