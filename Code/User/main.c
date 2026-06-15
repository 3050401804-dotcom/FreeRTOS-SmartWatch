/*
 * ========================================================================
 * 智能手表 - FreeRTOS V9.0.0
 * STM32F103R6 + DS1302 + SSD1306 OLED + DHT11 + 蜂鸣器 + 按键
 * ========================================================================
 *
 * 引脚映射:
 *   DS1302   : PA0(CE) PA1(CLK) PA2(IO)
 *   OLED I2C : PB6(SCL) PB7(SDA)
 *   DHT11    : PA6(DATA)
 *   蜂鸣器   : PB15 (低电平有效)
 *   LED      : PB8  (低电平有效)
 *   按键     : PB0(确认) PB1(模式) PB2(+) PB3(-)  (低电平有效)
 *
 * 按键功能 (40ms 软件消抖):
 *   PB0(确认) - 开关闹钟 / 进入编辑 / 下一项 / 确认退出
 *   PB1(模式) - 退出编辑 / 轮换页面 (时钟->闹钟->时间->阈值)
 *   PB2(+)    - 当前编辑字段数值加
 *   PB3(-)    - 当前编辑字段数值减
 *
 * 4个UI页面:
 *   0: 时钟主页 - 日期、时间、温度、湿度、闹钟状态
 *   1: 闹钟设置 - 时、分、开关
 *   2: 时间校准 - 年/月/日/时/分/秒, 退出时写入DS1302
 *   3: 阈值设置 - 温度上限 / 湿度上限 / 湿度下限
 *
 * 5个FreeRTOS任务:
 *   | 任务    | 优先级 | 周期   | 功能                                |
 *   |---------|--------|--------|-------------------------------------|
 *   | vAlarm  | 4      | 500ms  | 检查闹钟 + 温湿度超限报警            |
 *   | vClock  | 4      | 100ms  | 读取DS1302时间到 g_time             |
 *   | vKey    | 3      | 20ms   | 扫描4个按键, 40ms消抖               |
 *   | vDisp   | 2      | 50ms   | OLED渲染 (唯一I2C写入者)            |
 *   | vSens   | 2      | 2s     | 读取DHT11 (读数期间升至优先级4)      |
 *
 * 4个互斥锁保护所有共享数据:
 *   mTime   - 保护 g_time (DS1302时间)
 *   mSensor - 保护 g_sensor (DHT11读数)
 *   mState  - 保护 UI状态 + 闹钟/阈值设置
 *   mOLED   - 串行化SSD1306 I2C访问
 *
 * vClock 每次更新后通过 xTaskNotifyGive 通知 vDisp 刷新。
 *
 * 报警触发条件:
 *   - 时间闹钟开启 + 当前时间匹配 (前10秒蜂鸣)
 *   - 温度 > g_tempHi 阈值
 *   - 湿度超出 [g_humLo, g_humHi] 范围
 * ========================================================================
 */

/*---- 标准库 & HAL ----*/
#include "stm32f10x.h"
#include <stdio.h>
#include <string.h>

/*---- FreeRTOS 内核 ----*/
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

/*---- 应用驱动 ----*/
#include "delay.h"      /* SysTick保存/恢复延时, 兼容FreeRTOS */
#include "OLED.h"       /* SSD1306 128x64 I2C 显示屏 */
#include "KEY.h"        /* PB0~PB4 按键输入 */
#include "LED.h"        /* PB8 LED / PB15 蜂鸣器宏 */
#include "DS1302.h"     /* DS1302 RTC时钟芯片, 数据存入 label2[] */
#include "DHT11.h"      /* DHT11 温湿度传感器 */

/*=========================================================================*/
/*  数据类型                                                               */
/*=========================================================================*/
typedef struct {
    uint8_t year, month, day, hour, minute, second;
} TimeData_t;

typedef struct {
    int8_t  temperature;    /* 摄氏度 */
    uint8_t humidity;       /* 百分比 */
} SensorData_t;

/* 页面枚举 */
typedef enum {
    PAGE_CLOCK,             /* 0: 时钟主页 */
    PAGE_ALARM,             /* 1: 闹钟设置 */
    PAGE_TIME,              /* 2: 时间校准 */
    PAGE_THRESH             /* 3: 阈值设置 */
} Page_t;

/*=========================================================================*/
/*  全局共享状态 (均由互斥锁保护)                                          */
/*=========================================================================*/
static TimeData_t   g_time;             /* 当前DS1302时间 */
static SensorData_t g_sensor;           /* 最新DHT11读数 */
static Page_t       g_page       = PAGE_CLOCK;
static uint8_t      g_needsClear = 0;   /* 置位时Display清屏 */

/* 用户设置 */
static uint8_t g_alarmHour = 7;         /* 闹钟时 (0-23) */
static uint8_t g_alarmMin  = 0;         /* 闹钟分 (0-59) */
static uint8_t g_alarmOn   = 0;         /* 1=开启, 0=关闭 */
static uint8_t g_editField = 0;         /* 0=浏览, 1..N=正在编辑的字段 */
static int8_t  g_tempHi    = 40;        /* 温度上限 (摄氏度) */
static uint8_t g_humHi     = 80;        /* 湿度上限 (%) */
static uint8_t g_humLo     = 20;        /* 湿度下限 (%) */

/* 时间校准缓存: 年, 月, 日, 时, 分, 秒 */
static uint8_t g_setBuf[6] = {26, 6, 7, 15, 32, 10};

/* 显示文本缓存 (仅vDisp在持有mOLED时使用) */
static char lcd_buf[48];

/*---- 互斥锁句柄 ----*/
static SemaphoreHandle_t mTime;     /* 保护 g_time */
static SemaphoreHandle_t mSensor;   /* 保护 g_sensor */
static SemaphoreHandle_t mState;    /* 保护 UI状态 + 闹钟/阈值设置 */
static SemaphoreHandle_t mOLED;     /* 串行化 SSD1306 I2C 访问 */

/*---- 任务句柄 ----*/
static TaskHandle_t hDisp;          /* 显示任务 */
static TaskHandle_t hClock;         /* 时钟任务 */
static TaskHandle_t hKey;           /* 按键扫描任务 */
static TaskHandle_t hAlarm;         /* 报警检查任务 */
static TaskHandle_t hSens;          /* 传感器任务 */

/*=========================================================================*/
/*  FreeRTOS 钩子 - 致命错误时停止CPU以便调试                               */
/*=========================================================================*/
void vApplicationMallocFailedHook(void)
{
    __disable_irq();        /* 堆内存耗尽 */
    while (1);
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;            /* 任务栈溢出 */
    (void)pcTaskName;
    __disable_irq();
    while (1);
}

/*=========================================================================*/
/*  vClock - 时钟任务 (优先级4, 周期100ms)                                  */
/*  从DS1302读取时间写入 g_time, 每次更新后通知Display刷新                  */
/*=========================================================================*/
static void vClock(void *pv)
{
    TickType_t last = xTaskGetTickCount();
    (void)pv;

    for (;;) {
        /* 读取DS1302到 label2[] 缓存 (已经完成BCD->十进制转换) */
        DS1302_Readtime();

        /* 互斥锁保护下发布到全局变量 */
        xSemaphoreTake(mTime, portMAX_DELAY);
        g_time.year   = label2[0];
        g_time.month  = label2[3];
        g_time.day    = label2[6];
        g_time.hour   = label2[8];
        g_time.minute = label2[11];
        g_time.second = label2[14];
        xSemaphoreGive(mTime);

        /* 唤醒Display任务刷新屏幕 */
        xTaskNotifyGive(hDisp);

        /* 阻塞到下一个100ms边界 */
        vTaskDelayUntil(&last, pdMS_TO_TICKS(100));
    }
}

/*=========================================================================*/
/*  vKey - 按键扫描 (优先级3, 周期20ms)                                     */
/*  扫描PB0~PB3, 40ms软件消抖 (连续2次读到低电平才算有效按下)              */
/*                                                                         */
/*  各页面编辑流程:                                                         */
/*    闹钟页: 0 -> HH(1) -> MM(2) -> 确认(0)                                */
/*    时间页: 0 -> Y(1)->M(2)->D(3)->H(4)->M(5)->S(6) -> 写入DS1302        */
/*    阈值页: 0 -> 温度上限(1) -> 湿度上限(2) -> 湿度下限(3) -> 确认(0)     */
/*=========================================================================*/
static void vKey(void *pv)
{
    TickType_t last = xTaskGetTickCount();
    uint8_t prev[4] = {1, 1, 1, 1};   /* 上次扫描 (1=释放) */
    uint8_t curr[4];                    /* 本次扫描 */
    uint8_t st[4]   = {0};            /* 稳定低电平计数器 (消抖用) */
    uint8_t i;
    (void)pv;

    for (;;) {
        /* 读取4个按键 (低电平有效: 0=按下, 1=释放) */
        curr[0] = PBin(0);      /* PB0 - 确认 */
        curr[1] = PBin(1);      /* PB1 - 模式 */
        curr[2] = PBin(2);      /* PB2 - 加 */
        curr[3] = PBin(3);      /* PB3 - 减 */

        for (i = 0; i < 4; i++) {
            if (curr[i] == 0 && prev[i] == 0) {
                st[i]++;                    /* 持续按下, 计数器加1 */
                if (st[i] == 2) {           /* 2次=40ms=有效按下 */
                    xSemaphoreTake(mState, portMAX_DELAY);

                    switch (i) {

                    /*---- PB1: 模式切换 / 退出编辑 ----*/
                    case 1:
                        if (g_editField) {
                            g_editField = 0;        /* 退出编辑模式 */
                            g_needsClear = 1;
                        } else {
                            g_page = (Page_t)((g_page + 1) % 4); /* 下一页 */
                            g_needsClear = 1;
                        }
                        break;

                    /*---- PB0: 确认 / 进入编辑 ----*/
                    case 0:
                        if (g_page == PAGE_CLOCK) {
                            /* 时钟页面: 开关闹钟 */
                            g_alarmOn = !g_alarmOn;
                            g_needsClear = 1;

                        } else if (g_page == PAGE_ALARM) {
                            /* 闹钟编辑: 0->时(1)->分(2)->完成(0) */
                            if (g_editField == 0)
                                g_editField = 1;
                            else if (g_editField == 1)
                                g_editField = 2;
                            else {
                                g_editField = 0;
                                g_needsClear = 1;
                            }

                        } else if (g_page == PAGE_TIME) {
                            /* 时间编辑: 0->Y(1)->M(2)->D(3)
                                          ->H(4)->M(5)->S(6)->写入DS1302 */
                            if (g_editField == 0)
                                g_editField = 1;
                            else if (g_editField < 6)
                                g_editField++;
                            else {
                                g_editField = 0;
                                g_needsClear = 1;
                                DS1302_SetTime(g_setBuf);   /* 写入硬件 */
                            }

                        } else if (g_page == PAGE_THRESH) {
                            /* 阈值编辑: 0->温度(1)->湿高(2)->湿低(3)->完成(0) */
                            if (g_editField == 0)
                                g_editField = 1;
                            else if (g_editField < 3)
                                g_editField++;
                            else {
                                g_editField = 0;
                                g_needsClear = 1;
                            }
                        }
                        break;

                    /*---- PB2: 加 ----*/
                    case 2:
                        if (g_page == PAGE_ALARM && g_editField == 1) {
                            g_alarmHour = (g_alarmHour + 1) % 24;

                        } else if (g_page == PAGE_ALARM && g_editField == 2) {
                            g_alarmMin  = (g_alarmMin  + 1) % 60;

                        } else if (g_page == PAGE_TIME
                                   && g_editField >= 1 && g_editField <= 6) {
                            /* 时间字段: 超出最大值则归零 */
                            uint8_t max[6] = {99, 12, 31, 23, 59, 59};
                            g_setBuf[g_editField - 1]++;
                            if (g_setBuf[g_editField - 1] > max[g_editField - 1])
                                g_setBuf[g_editField - 1] = 0;

                        } else if (g_page == PAGE_THRESH && g_editField == 1) {
                            if (g_tempHi < 85)  g_tempHi++;
                        } else if (g_page == PAGE_THRESH && g_editField == 2) {
                            if (g_humHi  < 100) g_humHi++;
                        } else if (g_page == PAGE_THRESH && g_editField == 3) {
                            if (g_humLo  < 100) g_humLo++;
                        }
                        break;

                    /*---- PB3: 减 ----*/
                    case 3:
                        if (g_page == PAGE_ALARM && g_editField == 1) {
                            g_alarmHour = (g_alarmHour == 0) ? 23
                                                             : g_alarmHour - 1;

                        } else if (g_page == PAGE_ALARM && g_editField == 2) {
                            g_alarmMin  = (g_alarmMin  == 0) ? 59
                                                             : g_alarmMin  - 1;

                        } else if (g_page == PAGE_TIME
                                   && g_editField >= 1 && g_editField <= 6) {
                            /* 时间字段: 0减到最大值 */
                            uint8_t m[6] = {99, 12, 31, 23, 59, 59};
                            if (g_setBuf[g_editField - 1] == 0)
                                g_setBuf[g_editField - 1] = m[g_editField - 1];
                            else
                                g_setBuf[g_editField - 1]--;

                        } else if (g_page == PAGE_THRESH && g_editField == 1) {
                            if (g_tempHi > -20) g_tempHi--;
                        } else if (g_page == PAGE_THRESH && g_editField == 2) {
                            if (g_humHi  > 0)   g_humHi--;
                        } else if (g_page == PAGE_THRESH && g_editField == 3) {
                            if (g_humLo  > 0)   g_humLo--;
                        }
                        break;
                    }

                    xSemaphoreGive(mState);
                    xTaskNotifyGive(hDisp);     /* 通知Display刷新 */
                }
            } else {
                st[i] = 0;      /* 按键释放, 复位消抖计数 */
            }
            prev[i] = curr[i];
        }

        vTaskDelayUntil(&last, pdMS_TO_TICKS(20));
    }
}

/*=========================================================================*/
/*  vDisp - 显示任务 (优先级2, 周期50ms)                                    */
/*  渲染当前页面到 SSD1306 128x64 OLED (I2C)                                */
/*  所有I2C访问由 mOLED 互斥锁串行化, 保证不花屏                            */
/*  正在编辑的字段显示为 >[...] 光标                                        */
/*=========================================================================*/
static void vDisp(void *pv)
{
    TickType_t last = xTaskGetTickCount();
    TimeData_t   tm;
    Page_t       page;
    SensorData_t sd;
    uint8_t alOn, alH, alM;
    (void)pv;

    for (;;) {
        /* 等待 Clock 或 Key 的通知, 或50ms超时 */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(50));

        /* 互斥锁保护下获取各共享数据快照 */
        xSemaphoreTake(mTime, pdMS_TO_TICKS(10));
        tm = g_time;
        xSemaphoreGive(mTime);

        xSemaphoreTake(mState, pdMS_TO_TICKS(10));
        page = g_page;
        alOn = g_alarmOn;
        alH  = g_alarmHour;
        alM  = g_alarmMin;
        xSemaphoreGive(mState);

        xSemaphoreTake(mSensor, pdMS_TO_TICKS(5));
        sd = g_sensor;
        xSemaphoreGive(mSensor);

        /* 独占OLED I2C总线 */
        xSemaphoreTake(mOLED, portMAX_DELAY);

        /* 页面切换时清屏 */
        if (g_needsClear) {
            OLED_Clear();
            xSemaphoreTake(mState, portMAX_DELAY);
            g_needsClear = 0;
            xSemaphoreGive(mState);
        }

        /* 绘制当前页面 */
        switch (page) {

        /*======== 页面0: 时钟主页 ========*/
        case PAGE_CLOCK:
            /* 第0行: 日期 20YY-MM-DD */
            sprintf(lcd_buf, "20%02d-%02d-%02d",
                    tm.year, tm.month, tm.day);
            OLED_ShowString(0, 0, lcd_buf, 16);

            /* 第2行: 时间 HH:MM:SS */
            sprintf(lcd_buf, "  %02d:%02d:%02d",
                    tm.hour, tm.minute, tm.second);
            OLED_ShowString(0, 2, lcd_buf, 16);

            /* 第4行: 温度 湿度 */
            sprintf(lcd_buf, "T:%dC H:%d%%",
                    sd.temperature, sd.humidity);
            OLED_ShowString(0, 4, lcd_buf, 16);

            /* 第6行: 闹钟状态 */
            sprintf(lcd_buf, "Alarm %s", alOn ? "ON " : "OFF");
            OLED_ShowString(0, 6, lcd_buf, 16);
            break;

        /*======== 页面1: 闹钟设置 ========*/
        case PAGE_ALARM: {
            uint8_t ef;
            xSemaphoreTake(mState, pdMS_TO_TICKS(5));
            ef = g_editField;
            xSemaphoreGive(mState);

            OLED_ShowString(0, 0, "-- Alarm Set --", 16);

            /* 用 >[...] 标示正在编辑的字段 */
            if (ef == 1)
                sprintf(lcd_buf, ">[%02d]:%02d  %s",
                        alH, alM, alOn ? "ON" : "OFF");
            else if (ef == 2)
                sprintf(lcd_buf, "> %02d:[%02d] %s",
                        alH, alM, alOn ? "ON" : "OFF");
            else
                sprintf(lcd_buf, "  %02d:%02d  %s",
                        alH, alM, alOn ? "ON" : "OFF");
            OLED_ShowString(0, 2, lcd_buf, 16);
            break;
        }

        /*======== 页面2: 时间校准 ========*/
        case PAGE_TIME: {
            uint8_t ef;
            xSemaphoreTake(mState, pdMS_TO_TICKS(5));
            ef = g_editField;
            xSemaphoreGive(mState);

            OLED_ShowString(0, 0, "-- Time Calib --", 16);

            /* 第2行: 日期 YY-MM-DD, 当前编辑字段带光标 */
            if (ef >= 1 && ef <= 3)
                sprintf(lcd_buf,
                    "%s%02d%s-%s%02d%s-%s%02d%s",
                    ef == 1 ? ">[" : "> ", g_setBuf[0],
                    ef == 1 ? "]"  : " ",
                    ef == 2 ? "["  : "-", g_setBuf[1],
                    ef == 2 ? "]"  : "-",
                    ef == 3 ? "["  : "-", g_setBuf[2],
                    ef == 3 ? "]"  : " ");
            else
                sprintf(lcd_buf, "  %02d-%02d-%02d",
                        g_setBuf[0], g_setBuf[1], g_setBuf[2]);
            OLED_ShowString(0, 2, lcd_buf, 16);

            /* 第4行: 时间 HH:MM:SS, 当前编辑字段带光标 */
            if (ef >= 4 && ef <= 6)
                sprintf(lcd_buf,
                    "%s%02d%s:%s%02d%s:%s%02d%s",
                    ef == 4 ? ">[" : "> ", g_setBuf[3],
                    ef == 4 ? "]"  : " ",
                    ef == 5 ? "["  : ":", g_setBuf[4],
                    ef == 5 ? "]"  : ":",
                    ef == 6 ? "["  : ":", g_setBuf[5],
                    ef == 6 ? "]"  : " ");
            else
                sprintf(lcd_buf, "  %02d:%02d:%02d",
                        g_setBuf[3], g_setBuf[4], g_setBuf[5]);
            OLED_ShowString(0, 4, lcd_buf, 16);
            break;
        }

        /*======== 页面3: 阈值设置 ========*/
        case PAGE_THRESH: {
            uint8_t ef;
            xSemaphoreTake(mState, pdMS_TO_TICKS(5));
            ef = g_editField;
            xSemaphoreGive(mState);

            OLED_ShowString(0, 0, "-- Thresholds --", 16);

            /* 第2行: 温度上限 */
            sprintf(lcd_buf, "%sT Hi:%dC",
                    ef == 1 ? ">[" : "> ", g_tempHi);
            OLED_ShowString(0, 2, lcd_buf, 16);

            /* 第4行: 湿度上限 */
            sprintf(lcd_buf, "%sH Hi:%d%%",
                    ef == 2 ? ">[" : "> ", g_humHi);
            OLED_ShowString(0, 4, lcd_buf, 16);

            /* 第6行: 湿度下限 */
            sprintf(lcd_buf, "%sH Lo:%d%%",
                    ef == 3 ? ">[" : "> ", g_humLo);
            OLED_ShowString(0, 6, lcd_buf, 16);
            break;
        }
        }

        /* 释放OLED I2C总线 */
        xSemaphoreGive(mOLED);

        vTaskDelayUntil(&last, pdMS_TO_TICKS(50));
    }
}

/*=========================================================================*/
/*  vAlarm - 报警检查 (优先级4, 周期500ms)                                  */
/*  三个独立报警源, 任一触发则 BEEP=0 + LED=0:                              */
/*    1. 时间闹钟: 匹配设定 HH:MM, 每分钟前10秒蜂鸣                         */
/*    2. 温度超限: 超过 g_tempHi 阈值                                       */
/*    3. 湿度超限: 超出 [g_humLo, g_humHi] 范围                             */
/*=========================================================================*/
static void vAlarm(void *pv)
{
    TickType_t last = xTaskGetTickCount();
    TimeData_t   tm;
    uint8_t      alOn, alH, alM;
    SensorData_t sd;
    BaseType_t   beep;
    (void)pv;

    for (;;) {
        /* 快照时间 */
        xSemaphoreTake(mTime, pdMS_TO_TICKS(10));
        tm = g_time;
        xSemaphoreGive(mTime);

        /* 快照闹钟设置 */
        xSemaphoreTake(mState, pdMS_TO_TICKS(10));
        alOn = g_alarmOn;
        alH  = g_alarmHour;
        alM  = g_alarmMin;
        xSemaphoreGive(mState);

        /* 快照传感器数据 */
        xSemaphoreTake(mSensor, pdMS_TO_TICKS(5));
        sd = g_sensor;
        xSemaphoreGive(mSensor);

        beep = pdFALSE;

        /* 条件1: 时间闹钟 */
        if (alOn && tm.hour == alH && tm.minute == alM
            && tm.second < 10)
            beep = pdTRUE;

        /* 条件2: 温度超限 */
        if (sd.temperature > g_tempHi)
            beep = pdTRUE;

        /* 条件3: 湿度超限 */
        if (sd.humidity > g_humHi || sd.humidity < g_humLo)
            beep = pdTRUE;

        /* 驱动蜂鸣器和LED (低电平有效) */
        BEEP = beep ? 0 : 1;
        LED  = beep ? 0 : 1;

        vTaskDelayUntil(&last, pdMS_TO_TICKS(500));
    }
}

/*=========================================================================*/
/*  vSens - 传感器读取 (优先级2, 周期2s)                                    */
/*  读取DHT11温湿度。读取期间提升自身优先级到4,                              */
/*  防止Display(同为优先级2)抢占破坏~30ms的位操作时序                        */
/*=========================================================================*/
static void vSens(void *pv)
{
    TickType_t last = xTaskGetTickCount();
    (void)pv;

    for (;;) {
        /* 提升优先级防止 Display 抢占DHT11时序 */
        vTaskPrioritySet(NULL, 4);
        DHT11_ReadData();
        vTaskPrioritySet(NULL, 2);

        /* 发布传感器数据 */
        xSemaphoreTake(mSensor, portMAX_DELAY);
        g_sensor.temperature = DHT11.Tem_H;
        g_sensor.humidity    = DHT11.Hum_H;
        xSemaphoreGive(mSensor);

        vTaskDelayUntil(&last, pdMS_TO_TICKS(2000));
    }
}

/*=========================================================================*/
/*  HW_Init - 硬件初始化 (调度器启动前执行)                                  */
/*=========================================================================*/
static void HW_Init(void)
{
    /* NVIC优先级分组: 2位抢占, 2位响应 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    delay_init();           /* SysTick保存/恢复延时初始化 */
    OLED_Init();            /* SSD1306 I2C 初始化 */
    OLED_Clear();
    KEY_init();             /* PB0~PB4 上拉输入 */
    LED_init();             /* PB8+PB15 推挽输出 */
    DHT11_Init();           /* PA6 推挽输出 */
    DS1302_init(g_setBuf);  /* DS1302 初始化 (PA0~PA2) */
    DS1302_SetTime(g_setBuf);

    BEEP = 1;               /* 蜂鸣器关 */
    LED  = 1;               /* LED关 */

    /* 启动画面 */
    OLED_ShowString(0, 2, " SmartWatch", 16);
}

/*=========================================================================*/
/*  main - 创建互斥锁和任务, 启动调度器                                     */
/*=========================================================================*/
int main(void)
{
    HW_Init();

    /* 创建4个互斥锁保护共享数据 */
    mTime   = xSemaphoreCreateMutex();
    mSensor = xSemaphoreCreateMutex();
    mState  = xSemaphoreCreateMutex();
    mOLED   = xSemaphoreCreateMutex();

    /* 创建5个应用任务 (优先级从高到低) */
    xTaskCreate(vAlarm, "Alarm", 160, NULL, 4, &hAlarm);
    xTaskCreate(vClock, "Clock", 200, NULL, 4, &hClock);
    xTaskCreate(vKey,   "Key",   220, NULL, 3, &hKey);
    xTaskCreate(vDisp,  "Disp",  350, NULL, 2, &hDisp);
    xTaskCreate(vSens,  "Sens",  160, NULL, 2, &hSens);

    /* 启动FreeRTOS调度器 - 永不返回 */
    vTaskStartScheduler();

    while (1);      /* 不可达 */
}
