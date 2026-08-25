#include "unity.h"
#include "self_protocol.h"
#include "self_protocol_cmd.h"
#include "string.h"

#define TEST_FRAME_CAPACITY 8

typedef struct {
    u8 command;
    u8 data_len;
    u8 data[SELF_PROTO_MAX_DATA];
} received_frame_t;

static self_protocol_ctx_t protocol_ctx;
static received_frame_t received_frames[TEST_FRAME_CAPACITY];
static u8 received_count;

static void receive_frame(void *priv,
                          u8 command,
                          const u8 *data,
                          u8 data_len)
{
    received_frame_t *frame;

    (void)priv;
    if (received_count >= TEST_FRAME_CAPACITY) {
        return;
    }

    frame = &received_frames[received_count++];
    frame->command = command;
    frame->data_len = data_len;
    if (data_len != 0) {
        memcpy(frame->data, data, data_len);
    }
}

void setUp(void)
{
    self_protocol_init(&protocol_ctx);
    memset(received_frames, 0, sizeof(received_frames));
    received_count = 0;
}

void tearDown(void)
{
}

static u16 make_frame(u8 command,
                      const u8 *data,
                      u8 data_len,
                      u8 *output)
{
    return self_protocol_encode(command,
                               data,
                               data_len,
                               output,
                               SELF_PROTO_MAX_FRAME_SIZE);
}

static void test_crc16_standard_vector(void)
{
    static const u8 data[] = "123456789";

    TEST_ASSERT_EQUAL_HEX16(0x4B37,
                            self_protocol_crc16(data, sizeof(data) - 1));
}

static void test_command_table_values(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x01, SELF_CMD_SET_POWER);
    TEST_ASSERT_EQUAL_HEX8(0x02, SELF_CMD_SET_MODE);
    TEST_ASSERT_EQUAL_HEX8(0x81, SELF_CMD_MAKE_RESPONSE(SELF_CMD_SET_POWER));
    TEST_ASSERT_EQUAL_HEX8(0x82, SELF_CMD_MAKE_RESPONSE(SELF_CMD_SET_MODE));
    TEST_ASSERT_EQUAL_HEX8(0x01, SELF_MODE_COMFORT);
    TEST_ASSERT_EQUAL_HEX8(0x04, SELF_MODE_AUTO);
}

static void test_encode_empty_data(void)
{
    u8 frame[SELF_PROTO_MAX_FRAME_SIZE];
    u16 frame_len = make_frame(0x03, NULL, 0, frame);

    TEST_ASSERT_EQUAL_UINT16(6, frame_len);
    TEST_ASSERT_EQUAL_HEX8(0xAA, frame[0]);
    TEST_ASSERT_EQUAL_HEX8(0x55, frame[1]);
    TEST_ASSERT_EQUAL_HEX8(0x03, frame[2]);
    TEST_ASSERT_EQUAL_UINT8(0, frame[3]);
}

static void test_encode_rejects_invalid_arguments(void)
{
    u8 frame[SELF_PROTO_MAX_FRAME_SIZE];
    u8 data[SELF_PROTO_MAX_DATA + 1] = {0};

    TEST_ASSERT_EQUAL_UINT16(0,
        self_protocol_encode(1, data, SELF_PROTO_MAX_DATA + 1,
                            frame, sizeof(frame)));
    TEST_ASSERT_EQUAL_UINT16(0,
        self_protocol_encode(1, NULL, 1, frame, sizeof(frame)));
    TEST_ASSERT_EQUAL_UINT16(0,
        self_protocol_encode(1, data, 1, frame, 6));
}

static void test_parse_complete_frame(void)
{
    u8 data[] = {1, 2, 3};
    u8 frame[SELF_PROTO_MAX_FRAME_SIZE];
    u16 frame_len = make_frame(0x10, data, sizeof(data), frame);

    TEST_ASSERT_EQUAL_UINT16(1,
        self_protocol_feed(&protocol_ctx, frame, frame_len,
                          receive_frame, NULL));
    TEST_ASSERT_EQUAL_UINT8(1, received_count);
    TEST_ASSERT_EQUAL_HEX8(0x10, received_frames[0].command);
    TEST_ASSERT_EQUAL_UINT8(sizeof(data), received_frames[0].data_len);
    TEST_ASSERT_EQUAL_MEMORY(data, received_frames[0].data,
                             sizeof(data));
}

static void test_parse_split_frame(void)
{
    u8 data[] = {4};
    u8 frame[SELF_PROTO_MAX_FRAME_SIZE];
    u16 frame_len = make_frame(0x11, data, sizeof(data), frame);

    TEST_ASSERT_EQUAL_UINT16(0,
        self_protocol_feed(&protocol_ctx, frame, 3, receive_frame, NULL));
    TEST_ASSERT_EQUAL_UINT8(0, received_count);

    TEST_ASSERT_EQUAL_UINT16(1,
        self_protocol_feed(&protocol_ctx, &frame[3], frame_len - 3,
                          receive_frame, NULL));
    TEST_ASSERT_EQUAL_UINT8(1, received_count);
}

static void test_parse_byte_by_byte(void)
{
    u8 data[] = {0x20, 0x21};
    u8 frame[SELF_PROTO_MAX_FRAME_SIZE];
    u16 frame_len = make_frame(0x12, data, sizeof(data), frame);
    u16 i;

    for (i = 0; i < frame_len; i++) {
        self_protocol_feed(&protocol_ctx, &frame[i], 1,
                          receive_frame, NULL);
    }

    TEST_ASSERT_EQUAL_UINT8(1, received_count);
    TEST_ASSERT_EQUAL_HEX8(0x12, received_frames[0].command);
}

static void test_parse_two_joined_frames(void)
{
    u8 first[SELF_PROTO_MAX_FRAME_SIZE];
    u8 second[SELF_PROTO_MAX_FRAME_SIZE];
    u8 joined[SELF_PROTO_MAX_FRAME_SIZE * 2];
    u16 first_len = make_frame(0x01, NULL, 0, first);
    u16 second_len = make_frame(0x02, NULL, 0, second);

    memcpy(joined, first, first_len);
    memcpy(&joined[first_len], second, second_len);

    TEST_ASSERT_EQUAL_UINT16(2,
        self_protocol_feed(&protocol_ctx, joined, first_len + second_len,
                          receive_frame, NULL));
    TEST_ASSERT_EQUAL_UINT8(2, received_count);
    TEST_ASSERT_EQUAL_HEX8(0x01, received_frames[0].command);
    TEST_ASSERT_EQUAL_HEX8(0x02, received_frames[1].command);
}

static void test_skip_garbage_before_frame(void)
{
    u8 frame[SELF_PROTO_MAX_FRAME_SIZE];
    u8 input[SELF_PROTO_MAX_FRAME_SIZE + 4] = {0x00, 0xAA, 0x10, 0x55};
    u16 frame_len = make_frame(0x20, NULL, 0, frame);

    memcpy(&input[4], frame, frame_len);

    self_protocol_feed(&protocol_ctx, input, frame_len + 4,
                      receive_frame, NULL);

    TEST_ASSERT_EQUAL_UINT8(1, received_count);
    TEST_ASSERT_EQUAL_HEX8(0x20, received_frames[0].command);
}

static void test_bad_crc_does_not_block_next_frame(void)
{
    u8 bad[SELF_PROTO_MAX_FRAME_SIZE];
    u8 good[SELF_PROTO_MAX_FRAME_SIZE];
    u8 input[SELF_PROTO_MAX_FRAME_SIZE * 2];
    u16 bad_len = make_frame(0x30, NULL, 0, bad);
    u16 good_len = make_frame(0x31, NULL, 0, good);

    bad[bad_len - 1] ^= 0xFF;
    memcpy(input, bad, bad_len);
    memcpy(&input[bad_len], good, good_len);

    self_protocol_feed(&protocol_ctx, input, bad_len + good_len,
                      receive_frame, NULL);

    TEST_ASSERT_EQUAL_UINT8(1, received_count);
    TEST_ASSERT_EQUAL_HEX8(0x31, received_frames[0].command);
}

static void test_invalid_length_does_not_block_next_frame(void)
{
    u8 invalid[] = {0xAA, 0x55, 0x40, SELF_PROTO_MAX_DATA + 1};
    u8 good[SELF_PROTO_MAX_FRAME_SIZE];
    u8 input[sizeof(invalid) + SELF_PROTO_MAX_FRAME_SIZE];
    u16 good_len = make_frame(0x41, NULL, 0, good);

    memcpy(input, invalid, sizeof(invalid));
    memcpy(&input[sizeof(invalid)], good, good_len);

    self_protocol_feed(&protocol_ctx, input, sizeof(invalid) + good_len,
                      receive_frame, NULL);

    TEST_ASSERT_EQUAL_UINT8(1, received_count);
    TEST_ASSERT_EQUAL_HEX8(0x41, received_frames[0].command);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc16_standard_vector);
    RUN_TEST(test_command_table_values);
    RUN_TEST(test_encode_empty_data);
    RUN_TEST(test_encode_rejects_invalid_arguments);
    RUN_TEST(test_parse_complete_frame);
    RUN_TEST(test_parse_split_frame);
    RUN_TEST(test_parse_byte_by_byte);
    RUN_TEST(test_parse_two_joined_frames);
    RUN_TEST(test_skip_garbage_before_frame);
    RUN_TEST(test_bad_crc_does_not_block_next_frame);
    RUN_TEST(test_invalid_length_does_not_block_next_frame);
    return UNITY_END();
}
