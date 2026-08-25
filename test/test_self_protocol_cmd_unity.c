/* 自定义协议命令处理主机测试：使用业务接口和发送接口替身。 */
#include "unity.h"
#include "self_protocol.h"
#include "self_protocol_cmd.h"
#include "App_mode.h"
#include "string.h"

static u8 sent_frame[SELF_PROTO_MAX_FRAME_SIZE];
static u16 sent_len;
static int power_call_count;
static int mode_call_count;
static uint8_t last_power;
static MODE_TYPE last_mode;
static int power_return;
static int mode_return;

/* 业务接口替身：记录协议层提交的开关机参数。 */
int App_Set_Power(uint8_t power)
{
    power_call_count++;
    last_power = power;
    return power_return;
}

/* 业务接口替身：记录协议层提交的模式参数。 */
int App_Set_Mode(MODE_TYPE mode)
{
    mode_call_count++;
    last_mode = mode;
    return mode_return;
}

/* 发送接口替身：复制应答帧，供测试检查。 */
static int capture_send(void *priv, const u8 *data, u16 len)
{
    (void)priv;
    TEST_ASSERT_TRUE(len <= sizeof(sent_frame));
    memcpy(sent_frame, data, len);
    sent_len = len;
    return 0;
}

static self_protocol_cmd_ctx_t cmd_ctx = {
    .send = capture_send,
    .send_priv = NULL,
};

void setUp(void)
{
    memset(sent_frame, 0, sizeof(sent_frame));
    sent_len = 0;
    power_call_count = 0;
    mode_call_count = 0;
    last_power = 0;
    last_mode = MODE_SHUTDOWN;
    power_return = APP_CONTROL_OK;
    mode_return = APP_CONTROL_OK;
}

void tearDown(void)
{
}

/* 检查统一应答格式和CRC。 */
static void assert_response(u8 request_command,
                            self_protocol_result_t expected_result)
{
    u16 received_crc;
    u16 calculated_crc;

    TEST_ASSERT_EQUAL_UINT16(7, sent_len);
    TEST_ASSERT_EQUAL_HEX8(SELF_PROTO_HEADER_0, sent_frame[0]);
    TEST_ASSERT_EQUAL_HEX8(SELF_PROTO_HEADER_1, sent_frame[1]);
    TEST_ASSERT_EQUAL_HEX8(SELF_CMD_MAKE_RESPONSE(request_command),
                           sent_frame[2]);
    TEST_ASSERT_EQUAL_UINT8(SELF_CMD_RESPONSE_DATA_LEN, sent_frame[3]);
    TEST_ASSERT_EQUAL_HEX8(expected_result, sent_frame[4]);

    received_crc = (u16)sent_frame[5] | ((u16)sent_frame[6] << 8);
    calculated_crc = self_protocol_crc16(&sent_frame[2], 3);
    TEST_ASSERT_EQUAL_HEX16(calculated_crc, received_crc);
}

static void test_set_power_on(void)
{
    u8 data[] = {SELF_POWER_ON};

    self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_POWER,
                             data, sizeof(data));

    TEST_ASSERT_EQUAL_INT(1, power_call_count);
    TEST_ASSERT_EQUAL_UINT8(SELF_POWER_ON, last_power);
    assert_response(SELF_CMD_SET_POWER, SELF_RESULT_OK);
}

static void test_set_power_off(void)
{
    u8 data[] = {SELF_POWER_OFF};

    self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_POWER,
                             data, sizeof(data));

    TEST_ASSERT_EQUAL_UINT8(SELF_POWER_OFF, last_power);
    assert_response(SELF_CMD_SET_POWER, SELF_RESULT_OK);
}

static void test_set_power_rejects_error_length(void)
{
    self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_POWER, NULL, 0);

    TEST_ASSERT_EQUAL_INT(0, power_call_count);
    assert_response(SELF_CMD_SET_POWER, SELF_RESULT_ERROR_LENGTH);
}

static void test_set_power_rejects_error_parameter(void)
{
    u8 data[] = {2};

    self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_POWER,
                             data, sizeof(data));

    TEST_ASSERT_EQUAL_INT(0, power_call_count);
    assert_response(SELF_CMD_SET_POWER, SELF_RESULT_ERROR_PARAMETER);
}

static void test_set_mode_accepts_all_modes(void)
{
    u8 mode;

    for (mode = SELF_MODE_COMFORT; mode <= SELF_MODE_AUTO; mode++) {
        u8 data[] = {mode};

        self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_MODE,
                                 data, sizeof(data));
        TEST_ASSERT_EQUAL_UINT8(mode, last_mode);
        assert_response(SELF_CMD_SET_MODE, SELF_RESULT_OK);
    }

    TEST_ASSERT_EQUAL_INT(4, mode_call_count);
}

static void test_set_mode_rejects_error_length(void)
{
    self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_MODE, NULL, 0);

    TEST_ASSERT_EQUAL_INT(0, mode_call_count);
    assert_response(SELF_CMD_SET_MODE, SELF_RESULT_ERROR_LENGTH);
}

static void test_set_mode_rejects_error_parameter(void)
{
    u8 data[] = {SELF_MODE_AUTO + 1};

    self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_MODE,
                             data, sizeof(data));

    TEST_ASSERT_EQUAL_INT(0, mode_call_count);
    assert_response(SELF_CMD_SET_MODE, SELF_RESULT_ERROR_PARAMETER);
}

static void test_set_mode_rejects_power_off_state(void)
{
    u8 data[] = {SELF_MODE_HOT};
    mode_return = APP_CONTROL_ERROR_STATE;

    self_protocol_cmd_handle(&cmd_ctx, SELF_CMD_SET_MODE,
                             data, sizeof(data));

    TEST_ASSERT_EQUAL_INT(1, mode_call_count);
    assert_response(SELF_CMD_SET_MODE, SELF_RESULT_ERROR_STATE);
}

static void test_unknown_command_returns_error(void)
{
    self_protocol_cmd_handle(&cmd_ctx, 0x20, NULL, 0);

    TEST_ASSERT_EQUAL_INT(0, power_call_count);
    TEST_ASSERT_EQUAL_INT(0, mode_call_count);
    assert_response(0x20, SELF_RESULT_UNKNOWN_CMD);
}

static void test_complete_frame_reaches_command_handler(void)
{
    self_protocol_ctx_t receive_ctx;
    u8 data[] = {SELF_MODE_HOT};
    u8 request[SELF_PROTO_MAX_FRAME_SIZE];
    u16 request_len;

    self_protocol_init(&receive_ctx);
    request_len = self_protocol_encode(SELF_CMD_SET_MODE,
                                       data,
                                       sizeof(data),
                                       request,
                                       sizeof(request));

    TEST_ASSERT_EQUAL_UINT16(1,
        self_protocol_feed(&receive_ctx,
                           request,
                           request_len,
                           self_protocol_cmd_handle,
                           &cmd_ctx));
    TEST_ASSERT_EQUAL_INT(1, mode_call_count);
    TEST_ASSERT_EQUAL_INT(MODE_HOT, last_mode);
    assert_response(SELF_CMD_SET_MODE, SELF_RESULT_OK);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_set_power_on);
    RUN_TEST(test_set_power_off);
    RUN_TEST(test_set_power_rejects_error_length);
    RUN_TEST(test_set_power_rejects_error_parameter);
    RUN_TEST(test_set_mode_accepts_all_modes);
    RUN_TEST(test_set_mode_rejects_error_length);
    RUN_TEST(test_set_mode_rejects_error_parameter);
    RUN_TEST(test_set_mode_rejects_power_off_state);
    RUN_TEST(test_unknown_command_returns_error);
    RUN_TEST(test_complete_frame_reaches_command_handler);
    return UNITY_END();
}
