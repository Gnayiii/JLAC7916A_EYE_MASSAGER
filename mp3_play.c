#include "server/audio_server.h"
#include "server/server_core.h"
#include "syscfg/syscfg_id.h"

/**
 * @description: 播放本地提示音
 * @param {char} *path
 * @return {*}
 */
int app_play_tone_file(const char *path)
{
    int err = 0;
    union audio_req req = {0};

    /* 打开能够播放的mp3文件 */
    FILE *file = fopen(path, "r");
    if (!file)
    {
        return -1;
    }

    /* 打开一个音频解码服务->代码闭源无法查看 */
    void *dec_server = server_open("audio_server", "dec");
    if (!dec_server)
    {
        goto __err;
    }

    /* 添加了一个循环播放提示音的任务（不需要）*/
    // server_register_event_handler_to_task(dec_server, dec_server, dec_server_event_handler, "app_core");

    /* 解码服务的参数列表 */
    req.dec.cmd = AUDIO_DEC_OPEN;      // 打开解码
    req.dec.volume = 50;               // 音量50, 范围0-100
    req.dec.output_buf_len = 4 * 1024; // 解码缓存4KB
    req.dec.file = file;               // 需要解码的音频文件句柄
    req.dec.sample_source = "dac";     // 播放源为DAC

    /* 读取配置的音量大小 */
    syscfg_read(CFG_MUSIC_VOL, &req.dec.volume, sizeof(req.dec.volume));

    /* 进行解码服务open */
    err = server_request(dec_server, AUDIO_REQ_DEC, &req);
    if (err)
    {
        goto __err;
    }

    /* 开始解码播放音频 */
    req.dec.cmd = AUDIO_DEC_START;

    /* 调用解码服务的start接口 */
    err = server_request(dec_server, AUDIO_REQ_DEC, &req);
    if (err)
    {
        goto __err;
    }


    return 0;

__err:

    if (dec_server)
    {
        server_close(dec_server);
    }
    if (file)
    {
        fclose(file);
    }

    return err;
}
