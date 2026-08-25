/* ============ App_mode 状态机单元测试（Unity 版） ============
 * 被测对象：真实文件 ../APP/App_mode.c（模式切换/关机/并发状态机）
 * 框架：Unity（test/unity/）
 *
 * 编译（在 test/ 目录）：
 *   gcc -D__APP_MODE_H -D__AVCTP_USER_H__ -include stub/App_mode.h \
 *       -finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall \
 *       -Istub -I../APP -I../include -Iunity -I../../../../include_lib \
 *       unity/unity.c ../APP/App_mode.c test_app_mode_unity.c \
 *       -o test_mode_unity.exe && ./test_mode_unity.exe
 *
 * 关键：-D__APP_MODE_H 跳过真 App_mode.h；-D__AVCTP_USER_H__ 跳过真 btstack 头；
 *       -include stub/App_mode.h 注入替身声明（枚举/全局量/硬件原型/临界区no-op）；
 *       -I../include 供 app_config.h 解析 CONFIG_VOICE_PROMPT_FILE_PATH；
 *       -I../../../../include_lib 必须放最后，供 btstack/avctp_user.h 定位。
 */

#include <string.h>
#include <stdio.h>
#include "unity.h"
#include "App_mode.h"

/* ============ 硬件替身：计数 + 可注入按键/音效路径 ============ */

int hot_on_c, hot_off_c, shock_run_c, shock_stop_c;
int pump_on_c, pump_off_c, invalve_on_c, invalve_off_c;
int outvalve_on_c, outvalve_off_c;
int led_on_c, led_off_c;
int tone_c;
char tone_path[64];

KEY_EVENT injected_key = KEY_NONE;

void Hot_on(void)          { hot_on_c++; }
void Hot_off(void)         { hot_off_c++; }
void Shock_Init(void)      {}
void Shock_run(void)       { shock_run_c++; }
void Shock_stop(void)      { shock_stop_c++; }
void Pump_on(void)         { pump_on_c++; }
void Pump_off(void)        { pump_off_c++; }
void Invalve_on(void)      { invalve_on_c++; }
void Invalve_off(void)     { invalve_off_c++; }
void Outvalve_on(void)     { outvalve_on_c++; }
void Outvalve_off(void)    { outvalve_off_c++; }
void LED_turn_on(uint32_t led)  { (void)led; led_on_c++; }
void LED_turn_off(uint32_t led) { (void)led; led_off_c++; }
void Key_Init(void)        {}
KEY_EVENT Key_event_get(void) { return injected_key; }

int app_play_tone_file(const char *path)
{
    tone_c++;
    strncpy(tone_path, path, sizeof(tone_path) - 1);
    tone_path[sizeof(tone_path) - 1] = '\0';
    return 0;
}

/* ============ 辅助函数 ============ */

/* 复位所有计数与状态机全局量（App_mode.c 定义的全局量，测试直接写回初始值） */
void setUp(void)
{
    hot_on_c = hot_off_c = 0;
    shock_run_c = shock_stop_c = 0;
    pump_on_c = pump_off_c = 0;
    invalve_on_c = invalve_off_c = 0;
    outvalve_on_c = outvalve_off_c = 0;
    led_on_c = led_off_c = 0;
    tone_c = 0;
    tone_path[0] = '\0';
    injected_key = KEY_NONE;

    start_flag = 0;
    mode_type = MODE_SHUTDOWN;
    mp3_flag = 0;
    led_mode = LED_NONE;
    shutdown_flag = 0;
    hot_flag = 0;
    vib_flag = 0;
    auto_flag = 0;
    pump_flag = 0;
    mode_time = 0;
    hw_on = 0;
}
void tearDown(void) {}

/* 模拟 Mode_task 的 50ms 节拍：每拍调一次 Mode_switch（mode_time 自增在 Comfort_mode 内） */
static void run_ticks(int n)
{
    for (int i = 0; i < n; i++) {
        Mode_switch();
    }
}

/* 开机：通过统一业务接口开机，再运行一个节拍进入舒适模式。 */
static void power_on(void)
{
    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Power(1));
    run_ticks(1);
}

/* 按键事件：注入按键 → LED_switch（ISR 路径）→ 一个节拍让 Mode_task 处理 */
static void press_key(KEY_EVENT ev)
{
    injected_key = ev;
    LED_switch();
    injected_key = KEY_NONE;
    run_ticks(1);
}

/* ============ 测试用例 ============ */

/* BT shutdown request: the next Mode_task cycle powers off all actuators. */
static void test_shutdown_via_api_powers_off_all_hw(void)
{
    power_on();                       /* 开机进舒适，气泵开启 */
    run_ticks(100);                   /* 运行一段，热/震/泵/阀处于各自状态 */
    int ho = hot_off_c, ss = shock_stop_c, po = pump_off_c;
    int io = invalve_off_c, oo = outvalve_off_c;

    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Power(0)); /* 仅提交关机状态 */
    TEST_ASSERT_EQUAL_INT(0, start_flag);
    TEST_ASSERT_EQUAL_INT(MODE_SHUTDOWN, mode_type);

    run_ticks(1);                     /* Mode_task is the only runtime hardware owner */
    TEST_ASSERT_EQUAL_INT(1, shutdown_flag);
    TEST_ASSERT(hot_off_c > ho);      /* 热 已关 */
    TEST_ASSERT(shock_stop_c > ss);   /* 震 已停 */
    TEST_ASSERT(pump_off_c > po);     /* 泵 已关 */
    TEST_ASSERT(invalve_off_c > io);  /* 充气阀 已关 */
    TEST_ASSERT(outvalve_off_c > oo); /* 放气阀 已关 */
}

/* Concurrency regression: a stale running cycle may finish after a shutdown
 * request, but the next shutdown cycle must still power everything off. */
static void test_shutdown_self_heals_reopened_actuators(void)
{
    power_on();
    run_ticks(10);
    press_key(KEY_SHORT);       /* COMFORT→HOT */
    run_ticks(90);              /* HOT跑过预热 → Hot_on */
    TEST_ASSERT(hot_on_c >= 1);

    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Power(0)); /* hw_on保持置位 */
    int ho = hot_off_c, oo = outvalve_off_c;

    /* Simulate a stale running cycle finishing after the shutdown request. */
    Hot_on();                   /* 旧分派恢复 → 重新开加热 */
    Outvalve_on();              /* Comfort_mode中途恢复 → 重新开阀 */

    run_ticks(1);               /* 下一节拍进入SHUTDOWN case */
    TEST_ASSERT(hot_off_c > ho);      /* 修复前：闩锁跳过全关→加热永久开→红 */
    TEST_ASSERT(outvalve_off_c > oo); /* 修复前：阀门同样永久开→红 */
}

/* ①防重复：关机清理一次后，后续节拍不再重复全关（hybrid的hw_on清0后跳过；无条件全关版→红） */
static void test_shutdown_runs_all_off_only_once(void)
{
    power_on();
    run_ticks(10);

    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Power(0)); /* Mode_task运行前hw_on仍为1 */
    run_ticks(1);               /* 第一拍：hw_on==1 → 全关一次 → hw_on=0 */
    int ho = hot_off_c;

    run_ticks(10);              /* 后续10拍：hw_on==0 → 跳过，不重复关 */
    TEST_ASSERT_EQUAL_INT(ho, hot_off_c);  /* 无条件全关版每拍都关→计数继续涨→红 */
}

/* ①关机：按键长按关机 → Mode_switch 的 MODE_SHUTDOWN 分支全关（门控修复后的回归） */
static void test_shutdown_via_long_key_then_mode_task(void)
{
    power_on();
    run_ticks(100);
    int ho = hot_off_c, ss = shock_stop_c, po = pump_off_c;
    int io = invalve_off_c, oo = outvalve_off_c;

    press_key(KEY_LONG);              /* LED_switch 置 start_flag=0/SHUTDOWN，随后 Mode_switch 全关 */
    TEST_ASSERT_EQUAL_INT(0, start_flag);
    TEST_ASSERT_EQUAL_INT(MODE_SHUTDOWN, mode_type);
    TEST_ASSERT_EQUAL_INT(1, shutdown_flag);
    TEST_ASSERT(hot_off_c > ho);
    TEST_ASSERT(shock_stop_c > ss);
    TEST_ASSERT(pump_off_c > po);
    TEST_ASSERT(invalve_off_c > io);
    TEST_ASSERT(outvalve_off_c > oo);
}

/* 回归：开机进入舒适模式，气泵启动，LED=ONE，计时从入口重置 */
static void test_boot_enters_comfort_and_starts_pump(void)
{
    power_on();
    TEST_ASSERT_EQUAL_INT(1, start_flag);
    TEST_ASSERT_EQUAL_INT(MODE_COMFORT, mode_type);
    TEST_ASSERT(pump_on_c >= 1);
    TEST_ASSERT_EQUAL_INT(LED_ONE, led_mode);
    TEST_ASSERT(mode_time <= 2);      /* 入口重置计时，仅走了一拍 */
}

/* ②模式残留：舒适跑过90拍后切热敷 → mode_time 清零、不跳过预热（修复前继承→红） */
static void test_mode_time_reset_on_switch(void)
{
    power_on();                       /* mode_time=1 */
    run_ticks(99);                    /* mode_time=100（>90） */
    press_key(KEY_SHORT);             /* COMFORT→HOT，入口重置计时 */

    TEST_ASSERT(mode_time < 2);       /* 修复前继承100→断言红 */
    TEST_ASSERT_EQUAL_INT(0, hot_on_c);  /* 修复前<90为假直接开热→红 */
}

/* ②互斥：热敷跑过预热后切震动 → 加热被关闭（修复前VIB入口不关热→红） */
static void test_hot_to_vibration_stops_heat(void)
{
    power_on();
    run_ticks(100);
    press_key(KEY_SHORT);             /* →HOT，入口重置 */
    run_ticks(90);                    /* HOT 跑过90 → Hot_on */
    TEST_ASSERT(hot_on_c >= 1);       /* 确认加热已开启 */

    int ho = hot_off_c;
    press_key(KEY_SHORT);             /* HOT→VIBRATION，入口关热 */
    TEST_ASSERT(hot_off_c > ho);      /* 修复前不变→红 */
}

/* ②互斥（真实UI路径）：震动跑过预热后切自动 → 自动入口重置计时走预热段、停震
 * 注：UI按键是单向增模式 COMFORT→HOT→VIB→AUTO→NONE→COMFORT，从VIB按键只能到AUTO，
 * 这是现实中"震动→下一步"的真实路径；修复前AUTO入口不重置mode_time、继承≥90直接开震→红。 */
static void test_vibration_to_auto_stops_shock(void)
{
    power_on();                       /* mode_time=1 */
    run_ticks(10);
    press_key(KEY_SHORT);             /* COMFORT→HOT */
    run_ticks(10);
    press_key(KEY_SHORT);             /* HOT→VIBRATION */
    run_ticks(90);                    /* VIB 跑过90 → Shock_run */
    TEST_ASSERT(shock_run_c >= 1);    /* 确认震动已开启 */

    int ss = shock_stop_c;
    press_key(KEY_SHORT);             /* VIBRATION→AUTO，入口重置计时 → 走<90预热段停震 */
    TEST_ASSERT(shock_stop_c > ss);   /* 修复前：继承mode_time≥90直接开震不停→红 */
}

/* ②互斥（状态机级）：震动跑过预热后直接切热敷 → HOT入口停震
 * 注：UI按键无法从VIB到HOT（单向增模式），此处直接置 mode_type=MODE_HOT 模拟进入，
 * 验证HOT入口"进热敷先停震"的互斥逻辑（修复前HOT入口没有Shock_stop→红）。 */
static void test_vibration_to_hot_stops_shock(void)
{
    power_on();                       /* mode_time=1 */
    run_ticks(10);
    press_key(KEY_SHORT);             /* COMFORT→HOT */
    run_ticks(10);
    press_key(KEY_SHORT);             /* HOT→VIBRATION */
    run_ticks(90);                    /* VIB 跑过90 → Shock_run */
    TEST_ASSERT(shock_run_c >= 1);    /* 确认震动已开启 */

    int ss = shock_stop_c;
    mode_type = MODE_HOT;             /* 直接置HOT，模拟进入热敷（绕过按键环） */
    run_ticks(1);
    TEST_ASSERT(shock_stop_c > ss);   /* 修复前：HOT入口不停震→红 */
}

/* 回归：舒适模式气阀时序窗口（≤60慢放/停、61-90快速放气、91-120快速充气、121-180慢充、>180归零） */
static void test_comfort_valve_sequence_windows(void)
{
    power_on();                       /* mode_time=1 */
    TEST_ASSERT_EQUAL_INT(0, invalve_on_c);   /* 窗口1、2不充气 */

    run_ticks(60);                    /* mode_time 2..61（窗口1 + 窗口2首拍） */
    TEST_ASSERT(outvalve_on_c > 0);
    TEST_ASSERT(outvalve_off_c > 0);
    TEST_ASSERT_EQUAL_INT(0, invalve_on_c);

    run_ticks(29);                    /* mode_time 62..90：窗口2快速放气 */
    TEST_ASSERT(outvalve_on_c > 0);
    TEST_ASSERT_EQUAL_INT(0, invalve_on_c);

    run_ticks(30);                    /* mode_time 91..120：快速充气 */
    TEST_ASSERT(invalve_on_c > 0);

    run_ticks(60);                    /* mode_time 121..180：慢充 */
    run_ticks(1);                     /* mode_time=181 越界 → 归零关阀 */
    TEST_ASSERT_EQUAL_INT(0, mode_time);
    TEST_ASSERT(invalve_off_c > 0);
    TEST_ASSERT(outvalve_off_c > 0);
}

/* 回归：各模式提示音路径选择 */
static void test_mp3_path_selection(void)
{
    mode_type = MODE_SHUTDOWN;   MP3_switch();
    TEST_ASSERT(strstr(tone_path, "SHUTDOWN.mp3") != NULL);
    mode_type = MODE_COMFORT;    MP3_switch();
    TEST_ASSERT(strstr(tone_path, "MODE1.mp3") != NULL);
    mode_type = MODE_HOT;        MP3_switch();
    TEST_ASSERT(strstr(tone_path, "MODE2.mp3") != NULL);
    mode_type = MODE_VIBRATION;  MP3_switch();
    TEST_ASSERT(strstr(tone_path, "MODE3.mp3") != NULL);
    mode_type = MODE_AUTO;       MP3_switch();
    TEST_ASSERT(strstr(tone_path, "MODE4.mp3") != NULL);
}

/* 回归：关机态短按不切模式、不播提示音 */
static void test_short_press_ignored_when_off(void)
{
    press_key(KEY_SHORT);
    TEST_ASSERT_EQUAL_INT(0, start_flag);
    TEST_ASSERT_EQUAL_INT(MODE_SHUTDOWN, mode_type);
    TEST_ASSERT_EQUAL_INT(0, mp3_flag);
}

/* 回归：气泵只在模式入口启动一次，后续节拍不重复启动 */
static void test_pump_runs_only_on_entry(void)
{
    power_on();
    TEST_ASSERT_EQUAL_INT(1, pump_on_c);
    int p = pump_on_c;
    run_ticks(20);
    TEST_ASSERT_EQUAL_INT(p, pump_on_c);
}

/* 规格核对：热敷/震动/自动各自开气泵（直接进模式不经COMFORT也能供气）
 * 修复前三个入口只清pump_flag不Pump_on，仅靠"必经COMFORT"的UI顺序兜底→红 */
static void test_non_comfort_modes_open_pump(void)
{
    start_flag = 1;
    mode_type = MODE_HOT;       run_ticks(1);
    TEST_ASSERT(pump_on_c >= 1);  /* 热敷自开泵 */

    mode_type = MODE_VIBRATION; run_ticks(1);
    TEST_ASSERT(pump_on_c >= 2);  /* 震动自开泵 */

    mode_type = MODE_AUTO;      run_ticks(1);
    TEST_ASSERT(pump_on_c >= 3);  /* 自动自开泵 */
}

/* Safety: initialization must actively drive every actuator to OFF. */
static void test_mode_init_forces_all_hardware_off(void)
{
    Mode_Init();

    TEST_ASSERT(hot_off_c > 0);
    TEST_ASSERT(shock_stop_c > 0);
    TEST_ASSERT(pump_off_c > 0);
    TEST_ASSERT(invalve_off_c > 0);
    TEST_ASSERT(outvalve_off_c > 0);
    TEST_ASSERT_EQUAL_INT(0, hw_on);
}

/* Safety invariant: every running cycle arms the next shutdown cleanup. */
static void test_running_mode_sets_hw_on_before_shutdown(void)
{
    start_flag = 1;
    mode_type = MODE_COMFORT;

    Mode_switch();

    TEST_ASSERT_EQUAL_INT(1, hw_on);
    TEST_ASSERT(pump_on_c > 0);

    mode_type = MODE_SHUTDOWN;
    Mode_switch();

    TEST_ASSERT_EQUAL_INT(0, hw_on);
    TEST_ASSERT(pump_off_c > 0);
    TEST_ASSERT(hot_off_c > 0);
    TEST_ASSERT(invalve_off_c > 0);
    TEST_ASSERT(outvalve_off_c > 0);
}

static void test_app_set_power_is_idempotent(void)
{
    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Power(1));
    TEST_ASSERT_EQUAL_INT(1, start_flag);
    TEST_ASSERT_EQUAL_INT(MODE_COMFORT, mode_type);
    TEST_ASSERT_EQUAL_INT(1, mp3_flag);

    mp3_flag = 0;
    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Power(1));
    TEST_ASSERT_EQUAL_INT(0, mp3_flag); /* 重复开机不重复播报 */

    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Power(0));
    TEST_ASSERT_EQUAL_INT(0, start_flag);
    TEST_ASSERT_EQUAL_INT(MODE_SHUTDOWN, mode_type);
}

static void test_app_set_power_rejects_invalid_parameter(void)
{
    TEST_ASSERT_EQUAL_INT(APP_CONTROL_ERROR_PARAMETER, App_Set_Power(2));
    TEST_ASSERT_EQUAL_INT(0, start_flag);
}

static void test_app_set_mode_requires_power_on(void)
{
    TEST_ASSERT_EQUAL_INT(APP_CONTROL_ERROR_STATE, App_Set_Mode(MODE_HOT));
    TEST_ASSERT_EQUAL_INT(MODE_SHUTDOWN, mode_type);
}

static void test_app_set_mode_accepts_all_running_modes(void)
{
    App_Set_Power(1);
    mp3_flag = 0;

    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Mode(MODE_HOT));
    TEST_ASSERT_EQUAL_INT(MODE_HOT, mode_type);
    TEST_ASSERT_EQUAL_INT(1, mp3_flag);

    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Mode(MODE_VIBRATION));
    TEST_ASSERT_EQUAL_INT(MODE_VIBRATION, mode_type);
    TEST_ASSERT_EQUAL_INT(APP_CONTROL_OK, App_Set_Mode(MODE_AUTO));
    TEST_ASSERT_EQUAL_INT(MODE_AUTO, mode_type);
    TEST_ASSERT_EQUAL_INT(APP_CONTROL_ERROR_PARAMETER, App_Set_Mode(MODE_NONE));
}

/* ============ 程序入口 ============ */

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_shutdown_via_api_powers_off_all_hw);
    RUN_TEST(test_shutdown_self_heals_reopened_actuators);
    RUN_TEST(test_shutdown_runs_all_off_only_once);
    RUN_TEST(test_shutdown_via_long_key_then_mode_task);
    RUN_TEST(test_boot_enters_comfort_and_starts_pump);
    RUN_TEST(test_mode_time_reset_on_switch);
    RUN_TEST(test_hot_to_vibration_stops_heat);
    RUN_TEST(test_vibration_to_auto_stops_shock);
    RUN_TEST(test_vibration_to_hot_stops_shock);
    RUN_TEST(test_comfort_valve_sequence_windows);
    RUN_TEST(test_mp3_path_selection);
    RUN_TEST(test_short_press_ignored_when_off);
    RUN_TEST(test_pump_runs_only_on_entry);
    RUN_TEST(test_non_comfort_modes_open_pump);
    RUN_TEST(test_mode_init_forces_all_hardware_off);
    RUN_TEST(test_running_mode_sets_hw_on_before_shutdown);
    RUN_TEST(test_app_set_power_is_idempotent);
    RUN_TEST(test_app_set_power_rejects_invalid_parameter);
    RUN_TEST(test_app_set_mode_requires_power_on);
    RUN_TEST(test_app_set_mode_accepts_all_running_modes);
    return UNITY_END();
}
