/**
 * @file    secril-client.cpp
 *
 * @author  Myeongcheol Kim (mcmount.kim@samsung.com)
 *
 * @brief   RIL client library for multi-client support
 */

#define LOG_TAG "RILClient"
/*#define LOG_NDEBUG 0*/

#include <android/log.h>
#include <cutils/properties.h>
#include <cutils/record_stream.h>
#include <cutils/sockets.h>
#include <errno.h>
#include <fcntl.h>
#include <hardware_legacy/power.h>
#include <log/log.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "secril-client.h"

#define RIL_CLIENT_WAKE_LOCK "client-interface"

namespace android {

//---------------------------------------------------------------------------
// Defines
//---------------------------------------------------------------------------
#define RILD_PORT 7777
#define MULTI_CLIENT_SOCKET_NAME "VND_Multiclient"
#define MULTI_CLIENT_SOCKET_NAME_2 "VND_Multiclient2"
#define MULTI_CLIENT_Q_SOCKET_NAME "QMulticlient"

#define MAX_COMMAND_BYTES (8 * 1024)
#define REQ_POOL_SIZE 32
#define TOKEN_POOL_SIZE 32

// Constants for response types
#define RESPONSE_SOLICITED 0
#define RESPONSE_UNSOLICITED 1

#define RIL_UNSOL_OEM_RIL_RESET 0x2b0c

#define REQ_OEM_HOOK_RAW 59
#define REQ_SET_CALL_VOLUME 101
#define REQ_SET_AUDIO_PATH 102
#define REQ_SET_CALL_CLOCK_SYNC 103
#define REQ_SET_CALL_RECORDING 104
#define REQ_SET_CALL_MUTE 105
#define REQ_GET_CALL_MUTE 106
#define REQ_SET_CALL_VT_CTRL 107
#define REQ_SET_TWO_MIC_CTRL 108
#define REQ_SET_DHA_CTRL 109
#define REQ_SET_LOOPBACK 110
#define REQ_SECURE_SIM_LOCK 111
#define REQ_SET_AUDIO_MODE 112
#define REQ_SET_SOUND_CLOCK_MODE 113
#define REQ_SETUP_PUBLIC_SAFETY_PDN 114
#define REQ_SEND_OEM_IPC_CMD 115

// OEM request function ID
#define OEM_FUNC_SOUND 0x08
#define OEM_FUNC_MISC 0x11
#define OEM_FUNC_PUBLIC_SAFETY 0x53

#define OEM_MISC_SECURE_SIM_LOCK 0x63

// OEM request sub function ID
#define OEM_SND_SET_VOLUME_CTRL 0x03
#define OEM_SND_SET_AUDIO_PATH 0x05
#define OEM_SND_GET_AUDIO_PATH 0x06
#define OEM_SND_SET_VIDEO_CALL_CTRL 0x07
#define OEM_SND_SET_LOOPBACK_CTRL 0x08
#define OEM_SND_SET_VOICE_RECORDING_CTRL 0x09
#define OEM_SND_SET_CLOCK_CTRL 0x0A
#define OEM_SND_SET_MUTE 0x0B
#define OEM_SND_GET_MUTE 0x0C
#define OEM_SND_SET_TWO_MIC_CTL 0x0D
#define OEM_SND_SET_DHA_CTL 0x0E
#define OEM_SND_SET_AUDIO_MODE 0x10
#define OEM_SND_SET_SOUND_CLOCK_MODE 0x11
#define OEM_SND_SEND_OEM_IPC_CMD 0x12

namespace {

// Self-contained wire-compatible parcel avoiding a libbinder dependency.
class Parcel {
  public:
    Parcel() = default;
    ~Parcel() { free(mData); }

    Parcel(const Parcel&) = delete;
    Parcel& operator=(const Parcel&) = delete;

    const uint8_t* data() const { return mData; }
    size_t dataSize() const { return mDataSize > mDataPos ? mDataSize : mDataPos; }

    int setData(const uint8_t* buffer, size_t len) {
        free(mData);
        mData = nullptr;
        mDataSize = 0;
        mDataCapacity = 0;
        mDataPos = 0;
        if (len == 0) {
            return 0;
        }
        mData = static_cast<uint8_t*>(malloc(len));
        if (mData == nullptr) {
            return -ENOMEM;
        }
        memcpy(mData, buffer, len);
        mDataSize = len;
        mDataCapacity = len;
        return 0;
    }

    int writeInt32(int32_t val) {
        if (int err = ensureCapacity(4); err != 0) {
            return err;
        }
        memcpy(mData + mDataPos, &val, sizeof(val));
        advanceWrite(4);
        return 0;
    }

    int write(const void* data, size_t len) {
        const size_t padded = padSize(len);
        if (padded < len) {
            return -ENOMEM;
        }
        if (int err = ensureCapacity(padded); err != 0) {
            return err;
        }
        if (len > 0) {
            memcpy(mData + mDataPos, data, len);
        }
        if (padded > len) {
            memset(mData + mDataPos + len, 0, padded - len);
        }
        advanceWrite(padded);
        return 0;
    }

    int readInt32(int32_t* out) const {
        if (mDataPos > mDataSize || mDataSize - mDataPos < sizeof(*out)) {
            return -ENODATA;
        }
        memcpy(out, mData + mDataPos, sizeof(*out));
        mDataPos += sizeof(*out);
        return 0;
    }

    const void* readInplace(size_t len) const {
        const size_t padded = padSize(len);
        if (padded < len || mDataPos > mDataSize || mDataSize - mDataPos < padded) {
            return nullptr;
        }
        const void* ptr = mData + mDataPos;
        mDataPos += padded;
        return ptr;
    }

  private:
    static size_t padSize(size_t len) { return (len + 3) & ~static_cast<size_t>(3); }

    int ensureCapacity(size_t needed) {
        if (needed > SIZE_MAX - mDataPos) {
            return -ENOMEM;
        }
        const size_t required = mDataPos + needed;
        if (required <= mDataCapacity) {
            return 0;
        }
        size_t next = (mDataSize * 3) / 2 + 12;
        if (next < required) {
            next = required;
        }
        auto* grown = static_cast<uint8_t*>(realloc(mData, next));
        if (grown == nullptr) {
            return -ENOMEM;
        }
        mData = grown;
        mDataCapacity = next;
        return 0;
    }

    void advanceWrite(size_t len) {
        mDataPos += len;
        if (mDataPos > mDataSize) {
            mDataSize = mDataPos;
        }
    }

    uint8_t* mData = nullptr;
    size_t mDataSize = 0;
    size_t mDataCapacity = 0;
    mutable size_t mDataPos = 0;
};

}  // namespace

//---------------------------------------------------------------------------
// Type definitions
//---------------------------------------------------------------------------
typedef struct _ReqHistory {
    int token;    // token used for request
    uint32_t id;  // request ID
} ReqHistory;

typedef struct _ReqRespHandler {
    uint32_t id;            // request ID
    RilOnComplete handler;  // handler function
} ReqRespHandler;

typedef struct _UnsolHandler {
    uint32_t id;               // unsolicited response ID
    RilOnUnsolicited handler;  // handler function
} UnsolHandler;

typedef struct _RilClientPrv {
    HRilClient parent;
    uint8_t b_connect;  // connected to server?
    int sock;           // socket
    int pipefd[2];
    RecordStream* p_rs;
    pthread_mutex_t token_mutex;
    uint32_t token_pool;                         // each bit in token_pool used for token.
                                                 // so, pool size is 32.
    pthread_t tid_reader;                        // socket reader thread id
    ReqHistory history[TOKEN_POOL_SIZE];         // request history
    ReqRespHandler req_handlers[REQ_POOL_SIZE];  // request response handler list
    UnsolHandler unsol_handlers[REQ_POOL_SIZE];  // unsolicited response handler list
    RilOnError err_cb;                           // error callback
    void* err_cb_data;                           // error callback data
    uint8_t b_del_handler;
    void* client_data;
    pthread_mutex_t tx_mutex;
} RilClientPrv;

//---------------------------------------------------------------------------
// Local static function prototypes
//---------------------------------------------------------------------------
static void* RxReaderFunc(void* param);
static int processRxBuffer(RilClientPrv* prv, void* buffer, size_t buflen);
static uint32_t AllocateToken(RilClientPrv* prv);
static void FreeToken(RilClientPrv* prv, uint32_t token);
static uint8_t IsValidToken(RilClientPrv* prv, uint32_t token);
static int blockingWrite(int fd, const void* buffer, size_t len);
static int RecordReqHistory(RilClientPrv* prv, int token, uint32_t id);
static void ClearReqHistory(RilClientPrv* prv, int token);
static RilOnComplete FindReqHandler(RilClientPrv* prv, int token, uint32_t* id);
static RilOnUnsolicited FindUnsolHandler(RilClientPrv* prv, uint32_t id);
static int SendOemRequestHookRaw(HRilClient client, int req_id, char* data, size_t len);

/**
 * @fn  int RegisterUnsolicitedHandler(HRilClient client, uint32_t id, RilOnUnsolicited handler)
 *
 * @params  client: Client handle.
 *          id: Unsolicited response ID to which handler is registered.
 *          handler: Unsolicited handler. NULL for deregistration.
 *
 * @return  0 on success or error code.
 */
extern "C" int RegisterUnsolicitedHandler(HRilClient client, uint32_t id,
                                          RilOnUnsolicited handler) {
    RilClientPrv* client_prv;
    int match_slot = -1;
    int first_empty_slot = -1;
    int i;

    if (client == NULL || client->prv == NULL) return RIL_CLIENT_ERR_INVAL;

    client_prv = (RilClientPrv*)(client->prv);

    for (i = 0; i < REQ_POOL_SIZE; i++) {
        // Check if  there is matched handler.
        if (id == client_prv->unsol_handlers[i].id) {
            match_slot = i;
        }
        // Find first empty handler slot.
        if (first_empty_slot == -1 && client_prv->unsol_handlers[i].id == 0) {
            first_empty_slot = i;
        }
    }

    if (handler == NULL) {  // Unregister.
        if (match_slot >= 0) {
            memset(&(client_prv->unsol_handlers[match_slot]), 0, sizeof(UnsolHandler));
            return RIL_CLIENT_ERR_SUCCESS;
        } else {
            return RIL_CLIENT_ERR_SUCCESS;
        }
    } else {  // Register.
        if (match_slot >= 0) {
            client_prv->unsol_handlers[match_slot].handler = handler;  // Just update.
        } else if (first_empty_slot >= 0) {
            client_prv->unsol_handlers[first_empty_slot].id = id;
            client_prv->unsol_handlers[first_empty_slot].handler = handler;
        } else {
            return RIL_CLIENT_ERR_RESOURCE;
        }
    }

    return RIL_CLIENT_ERR_SUCCESS;
}

/**
 * @fn  int RegisterRequestCompleteHandler(HRilClient client, uint32_t id, RilOnComplete handler)
 *
 * @params  client: Client handle.
 *          id: Request ID to which handler is registered.
 *          handler: Request complete handler. NULL for deregistration.
 *
 * @return  0 on success or error code.
 */
extern "C" int RegisterRequestCompleteHandler(HRilClient client, uint32_t id,
                                              RilOnComplete handler) {
    RilClientPrv* client_prv;
    int match_slot = -1;
    int first_empty_slot = -1;
    int i;

    if (client == NULL || client->prv == NULL) return RIL_CLIENT_ERR_INVAL;

    client_prv = (RilClientPrv*)(client->prv);

    for (i = 0; i < REQ_POOL_SIZE; i++) {
        // Check if  there is matched handler.
        if (id == client_prv->req_handlers[i].id) {
            match_slot = i;
        }
        // Find first empty handler slot.
        if (first_empty_slot == -1 && client_prv->req_handlers[i].id == 0) {
            first_empty_slot = i;
        }
    }

    if (handler == NULL) {  // Unregister.
        if (match_slot >= 0) {
            memset(&(client_prv->req_handlers[match_slot]), 0, sizeof(ReqRespHandler));
            return RIL_CLIENT_ERR_SUCCESS;
        } else {
            return RIL_CLIENT_ERR_SUCCESS;
        }
    } else {  // Register.
        if (match_slot >= 0) {
            client_prv->req_handlers[match_slot].handler = handler;  // Just update.
        } else if (first_empty_slot >= 0) {
            client_prv->req_handlers[first_empty_slot].id = id;
            client_prv->req_handlers[first_empty_slot].handler = handler;
        } else {
            return RIL_CLIENT_ERR_RESOURCE;
        }
    }

    return RIL_CLIENT_ERR_SUCCESS;
}

/**
 * @fn  int RegisterErrorCallback(HRilClient client, RilOnError cb, void *data)
 *
 * @params  client: Client handle.
 *          cb: Error callback. NULL for unregistration.
 *          data: Callback data.
 *
 * @return  0 for success or error code.
 */
extern "C" int RegisterErrorCallback(HRilClient client, RilOnError cb, void* data) {
    RilClientPrv* client_prv;

    if (client == NULL || client->prv == NULL) return RIL_CLIENT_ERR_INVAL;

    client_prv = (RilClientPrv*)(client->prv);

    client_prv->err_cb = cb;
    client_prv->err_cb_data = data;

    return RIL_CLIENT_ERR_SUCCESS;
}

/**
 * @fn  HRilClient OpenClient_RILD(void)
 *
 * @params  None.
 *
 * @return  Client handle, NULL on error.
 */
extern "C" HRilClient OpenClient_RILD(void) {
    HRilClient client = (HRilClient)malloc(sizeof(struct RilClient));
    if (client == NULL) {
        return NULL;
    }

    auto* prv = (RilClientPrv*)malloc(sizeof(RilClientPrv));
    if (prv == NULL) {
        free(client);
        return NULL;
    }

    memset(prv, 0, sizeof(RilClientPrv));
    prv->parent = client;
    prv->sock = -1;

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&prv->token_mutex, &attr);
    pthread_mutex_init(&prv->tx_mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    client->prv = prv;
    return client;
}

static int Connect_RILD_Socket(HRilClient client, const char* socket_name, uint8_t check_fd) {
    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    if (client_prv->b_connect == 1) {
        return RIL_CLIENT_ERR_SUCCESS;
    }

    client_prv->sock =
            socket_local_client(socket_name, ANDROID_SOCKET_NAMESPACE_ABSTRACT, SOCK_STREAM);
    if (client_prv->sock < 0) {
        RLOGE("%s: Connecting failed. %s(%d)", __FUNCTION__, strerror(errno), errno);
        return RIL_CLIENT_ERR_CONNECT;
    }

    if (check_fd == 1 && client_prv->sock == 0) {
        RLOGE("%s: Connection is not safe, retry", __FUNCTION__);
        close(client_prv->sock);
        client_prv->sock = -1;
        return RIL_CLIENT_ERR_AGAIN;
    }

    RLOGD("%s: socket allocated %d", __FUNCTION__, client_prv->sock);

    if (fcntl(client_prv->sock, F_SETFL, O_NONBLOCK) < 0) {
        close(client_prv->sock);
        client_prv->sock = -1;
        return RIL_CLIENT_ERR_IO;
    }

    client_prv->p_rs = record_stream_new(client_prv->sock, MAX_COMMAND_BYTES);

    if (pipe(client_prv->pipefd) < 0) {
        close(client_prv->sock);
        client_prv->sock = -1;
        if (client_prv->p_rs != NULL) {
            record_stream_free(client_prv->p_rs);
            client_prv->p_rs = NULL;
        }
        RLOGE("%s: Creating command pipe failed. %s(%d)", __FUNCTION__, strerror(errno), errno);
        return RIL_CLIENT_ERR_IO;
    }

    if (fcntl(client_prv->pipefd[0], F_SETFL, O_NONBLOCK) < 0) {
        close(client_prv->sock);
        close(client_prv->pipefd[0]);
        close(client_prv->pipefd[1]);
        client_prv->sock = -1;
        if (client_prv->p_rs != NULL) {
            record_stream_free(client_prv->p_rs);
            client_prv->p_rs = NULL;
        }
        return RIL_CLIENT_ERR_IO;
    }

    client_prv->b_connect = 1;

    if (pthread_create(&(client_prv->tid_reader), NULL, RxReaderFunc, (void*)client_prv) != 0) {
        close(client_prv->sock);
        close(client_prv->pipefd[0]);
        close(client_prv->pipefd[1]);
        client_prv->sock = -1;
        client_prv->b_connect = 0;
        if (client_prv->p_rs != NULL) {
            record_stream_free(client_prv->p_rs);
            client_prv->p_rs = NULL;
        }
        RLOGE("%s: Can't create Reader thread. %s(%d)", __FUNCTION__, strerror(errno), errno);
        return RIL_CLIENT_ERR_CONNECT;
    }

    RLOGD("%s: Success to connect", __FUNCTION__);
    return RIL_CLIENT_ERR_SUCCESS;
}

extern "C" int Connect_RILD(HRilClient client) {
    return Connect_RILD_Socket(client, MULTI_CLIENT_SOCKET_NAME, 0);
}

extern "C" int Connect_RILD_CheckFD(HRilClient client) {
    return Connect_RILD_Socket(client, MULTI_CLIENT_SOCKET_NAME, 1);
}

extern "C" int Connect_QRILD(HRilClient client) {
    return Connect_RILD_Socket(client, MULTI_CLIENT_Q_SOCKET_NAME, 0);
}

extern "C" int Connect_RILD_Second(HRilClient client) {
    return Connect_RILD_Socket(client, MULTI_CLIENT_SOCKET_NAME_2, 0);
}

/**
 * @fn  int isConnected_RILD(HRilClient client)
 *
 * @params  client: Client handle.
 *
 * @return  0, or 1.
 */
extern "C" int isConnected_RILD(HRilClient client) {
    RilClientPrv* client_prv;

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    return client_prv->b_connect == 1;
}

/**
 * @fn  int Disconnect_RILD(HRilClient client)
 *
 * @params  client: Client handle.
 *
 * @return  0 on success, or error code.
 */
extern "C" int Disconnect_RILD(HRilClient client) {
    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock == -1) {
        return RIL_CLIENT_ERR_SUCCESS;
    }

    if (client_prv->b_connect == 0) {
        RLOGE("%s: Not Connected", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    if (client_prv->sock >= 0) {
        ssize_t ret;
        do {
            ret = write(client_prv->pipefd[1], "close", strlen("close"));
        } while (ret < 0 && errno == EINTR);

        if (ret >= 0) {
            client_prv->b_connect = 0;
            pthread_join(client_prv->tid_reader, NULL);
            return RIL_CLIENT_ERR_SUCCESS;
        }
    }

    client_prv->b_connect = 0;
    RLOGE("%s: write to close thread failed:%d-sock(%d) err:%d", __FUNCTION__,
          client_prv->pipefd[1], client_prv->sock, errno);
    return RIL_CLIENT_ERR_IO;
}

/**
 * @fn  int CloseClient_RILD(HRilClient client)
 *
 * @params  client: Client handle.
 *
 * @return  0 on success, or error code.
 */
extern "C" int CloseClient_RILD(HRilClient client) {
    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    Disconnect_RILD(client);

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    pthread_mutex_destroy(&client_prv->token_mutex);
    pthread_mutex_destroy(&client_prv->tx_mutex);
    free(client_prv);
    free(client);

    return RIL_CLIENT_ERR_SUCCESS;
}

/**
 * Set in-call volume.
 */
extern "C" int SetCallVolume(HRilClient client, SoundType type, int vol_level) {
    RilClientPrv* client_prv;
    int ret;
    char data[6] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_VOLUME_CTRL;
    data[2] = 0x00;
    data[3] = 0x06;
    data[4] = static_cast<char>(type);
    data[5] = static_cast<char>(vol_level);

    RegisterRequestCompleteHandler(client, REQ_SET_CALL_VOLUME, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_CALL_VOLUME, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_CALL_VOLUME, NULL);
    }

    return ret;
}

/**
 * Set external sound device path for noise reduction.
 */
extern "C" int SetCallAudioPath(HRilClient client, AudioPath path, ExtraVolume mode) {
    RilClientPrv* client_prv;
    int ret;
    char data[6] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_AUDIO_PATH;
    data[2] = 0x00;
    data[3] = 0x06;
    data[4] = static_cast<char>(path);
    data[5] = static_cast<char>(mode);

    RegisterRequestCompleteHandler(client, REQ_SET_AUDIO_PATH, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_AUDIO_PATH, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_AUDIO_PATH, NULL);
    }

    return ret;
}

/**
 * Set modem clock to master or slave.
 */
extern "C" int SetCallClockSync(HRilClient client, SoundClockCondition condition) {
    RilClientPrv* client_prv;
    int ret;
    char data[5] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_CLOCK_CTRL;
    data[2] = 0x00;
    data[3] = 0x05;
    data[4] = static_cast<char>(condition);

    RegisterRequestCompleteHandler(client, REQ_SET_CALL_CLOCK_SYNC, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_CALL_CLOCK_SYNC, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_CALL_CLOCK_SYNC, NULL);
    }

    return ret;
}

/**
 * Set modem VTCall clock to master or slave.
 */
extern "C" int SetVideoCallClockSync(HRilClient client, SoundClockCondition condition) {
    RilClientPrv* client_prv;
    int ret;
    char data[5] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_VIDEO_CALL_CTRL;
    data[2] = 0x00;
    data[3] = 0x05;
    data[4] = static_cast<char>(condition);

    RegisterRequestCompleteHandler(client, REQ_SET_CALL_VT_CTRL, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_CALL_VT_CTRL, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_CALL_VT_CTRL, NULL);
    }

    return ret;
}

/**
 * Set voice recording.
 */
extern "C" int SetCallRecord(HRilClient client, CallRecCondition condition) {
    RilClientPrv* client_prv;
    int ret;
    char data[5] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_VOICE_RECORDING_CTRL;
    data[2] = 0x00;
    data[3] = 0x05;
    data[4] = static_cast<char>(condition);

    RegisterRequestCompleteHandler(client, REQ_SET_CALL_RECORDING, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_CALL_RECORDING, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_CALL_RECORDING, NULL);
    }

    return ret;
}

/**
 * Set mute or unmute.
 */
extern "C" int SetMute(HRilClient client, MuteCondition condition) {
    RilClientPrv* client_prv;
    int ret;
    char data[5] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_MUTE;
    data[2] = 0x00;
    data[3] = 0x05;
    data[4] = static_cast<char>(condition);

    RegisterRequestCompleteHandler(client, REQ_SET_CALL_MUTE, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_CALL_MUTE, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_CALL_MUTE, NULL);
    }

    return ret;
}

/**
 * Get mute state.
 */
extern "C" int GetMute(HRilClient client, RilOnComplete handler) {
    RilClientPrv* client_prv;
    int ret;
    char data[4] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    client_prv->b_del_handler = 1;

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_GET_MUTE;
    data[2] = 0x00;  // data length
    data[3] = 0x04;  // data length

    RegisterRequestCompleteHandler(client, REQ_GET_CALL_MUTE, handler);

    ret = SendOemRequestHookRaw(client, REQ_GET_CALL_MUTE, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_GET_CALL_MUTE, NULL);
    }

    return ret;
}

extern "C" int SetTwoMicControl(HRilClient client, TwoMicSolDevice device, TwoMicSolReport report) {
    RilClientPrv* client_prv;
    int ret;
    char data[6] = {
            0,
    };

    RLOGV(" + %s", __FUNCTION__);

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_TWO_MIC_CTL;
    data[2] = 0x00;
    data[3] = 0x06;
    data[4] = static_cast<char>(device);
    data[5] = static_cast<char>(report);

    RegisterRequestCompleteHandler(client, REQ_SET_TWO_MIC_CTRL, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_TWO_MIC_CTRL, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_TWO_MIC_CTRL, NULL);
    }

    RLOGV(" - %s", __FUNCTION__);

    return ret;
}

extern "C" int SetDhaSolution(HRilClient client, DhaSolMode mode, DhaSolSelect select,
                              char* parameter) {
    RilClientPrv* client_prv;
    int ret;
    char data[30] = {
            0,
    };
    char tempPara[24] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    RLOGE("%s: DHA mode=%d, select=%d", __FUNCTION__, mode, select);

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_DHA_CTL;
    data[2] = 0x00;  // data length
    data[3] = 0x1E;  // data length
    data[4] = mode;
    data[5] = select;

    memcpy(tempPara, parameter, 24);
    for (int i = 0; i < 24; i++) data[6 + i] = tempPara[i];

    RegisterRequestCompleteHandler(client, REQ_SET_DHA_CTRL, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_DHA_CTRL, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_DHA_CTRL, NULL);
    }

    return ret;
}

/**
 * Set LoopbackTest mode, path.
 */
extern "C" int SetLoopbackTest(HRilClient client, LoopbackMode mode, AudioPath path) {
    RilClientPrv* client_prv;
    int ret;
    char data[6] = {
            0,
    };

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    // Make raw data
    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_LOOPBACK_CTRL;
    data[2] = 0x00;
    data[3] = 0x06;
    data[4] = static_cast<char>(mode);
    data[5] = static_cast<char>(path);

    RegisterRequestCompleteHandler(client, REQ_SET_LOOPBACK, NULL);

    ret = SendOemRequestHookRaw(client, REQ_SET_LOOPBACK, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_LOOPBACK, NULL);
    }

    return ret;
}

extern "C" int SetAudioMode(HRilClient client, int mode, int value) {
    char data[6] = {0};

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_AUDIO_MODE;
    data[2] = 0x00;
    data[3] = 0x06;
    data[4] = static_cast<char>(mode);
    data[5] = static_cast<char>(value);

    RLOGD("%s: Audio mode setting : %d", __FUNCTION__, value);

    RegisterRequestCompleteHandler(client, REQ_SET_AUDIO_MODE, NULL);

    int ret = SendOemRequestHookRaw(client, REQ_SET_AUDIO_MODE, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_AUDIO_MODE, NULL);
    }

    return ret;
}

extern "C" int SetSoundClockMode(HRilClient client, int mode) {
    char data[5] = {0};

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SET_SOUND_CLOCK_MODE;
    data[2] = 0x00;
    data[3] = 0x05;
    data[4] = static_cast<char>(mode);

    RLOGD("%s: Set sound clock mode : %d", __FUNCTION__, mode);

    RegisterRequestCompleteHandler(client, REQ_SET_SOUND_CLOCK_MODE, NULL);

    int ret = SendOemRequestHookRaw(client, REQ_SET_SOUND_CLOCK_MODE, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SET_SOUND_CLOCK_MODE, NULL);
    }

    return ret;
}

extern "C" int SendOemIpcCommand(HRilClient client, char mainCmd, char subCmd, char cmdType,
                                 void* ipcData, uint16_t ipcDataLen) {
    char data[1024] = {0};

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    if (ipcDataLen >= 0x3f6) {
        RLOGE("%s: Invalid ipcDataLen.", __FUNCTION__);
        return RIL_CLIENT_ERR_INVALID_DATA_LEN;
    }

    if (mainCmd != 0x09 || subCmd != 0x0f) {
        RLOGE("%s: Not supported command. mainCmd(%d) subCmd(%d)", __FUNCTION__, mainCmd, subCmd);
        return RIL_CLIENT_ERR_NOT_SUPPORTED;
    }

    const uint16_t totalLen = ipcDataLen + 11;
    const uint16_t ipcLen = ipcDataLen + 7;

    data[0] = OEM_FUNC_SOUND;
    data[1] = OEM_SND_SEND_OEM_IPC_CMD;
    data[2] = static_cast<char>(totalLen >> 8);
    data[3] = static_cast<char>(totalLen & 0xff);
    data[4] = static_cast<char>(ipcLen & 0xff);
    data[5] = static_cast<char>(ipcLen >> 8);
    data[6] = 0x00;
    data[7] = 0x00;
    data[8] = mainCmd;
    data[9] = subCmd;
    data[10] = cmdType;
    if (ipcDataLen > 0 && ipcData != NULL) {
        memcpy(data + 11, ipcData, ipcDataLen);
    }

    RLOGD("%s: Send OEM IPC command : mainCmd(%d), subCmd(%d), cmdType(%d), ipcDataLen(%d),",
          __FUNCTION__, mainCmd, subCmd, cmdType, ipcDataLen);

    RegisterRequestCompleteHandler(client, REQ_SEND_OEM_IPC_CMD, NULL);

    int ret = SendOemRequestHookRaw(client, REQ_SEND_OEM_IPC_CMD, data, totalLen);
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SEND_OEM_IPC_CMD, NULL);
    }

    return ret;
}

extern "C" int SetupPublicSafetyPdn(HRilClient client, uint8_t state, RilOnComplete handler) {
    char data[5] = {0};

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    client_prv->b_del_handler = 1;

    data[0] = OEM_FUNC_PUBLIC_SAFETY;
    data[1] = 0x02;
    data[2] = 0x00;
    data[3] = 0x05;
    data[4] = static_cast<char>(state);

    RegisterRequestCompleteHandler(client, REQ_SETUP_PUBLIC_SAFETY_PDN, handler);

    int ret = SendOemRequestHookRaw(client, REQ_SETUP_PUBLIC_SAFETY_PDN, data, sizeof(data));
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RLOGE("%s: failed.", __FUNCTION__);
        RegisterRequestCompleteHandler(client, REQ_SETUP_PUBLIC_SAFETY_PDN, NULL);
    }

    return ret;
}

extern "C" volatile int condition = 1;
extern "C" int RespLen = 0;
extern "C" char BufferTemp[1880] = {0};

extern "C" int ConvertReturnValue(int respLen, int sendRet, int reqType, int* copyOut) {
    switch (sendRet) {
        case RIL_CLIENT_ERR_SUCCESS:
            break;
        case RIL_CLIENT_ERR_AGAIN:
        case RIL_CLIENT_ERR_INIT:
        case RIL_CLIENT_ERR_INVAL:
        case RIL_CLIENT_ERR_CONNECT:
        case RIL_CLIENT_ERR_IO:
        case RIL_CLIENT_ERR_RESOURCE:
            return -1;
        case RIL_CLIENT_ERR_NOT_SUPPORTED:
            return -2;
        case 9:
            return -3;
        case RIL_CLIENT_ERR_INVALID_DATA_LEN:
            return -4;
        default:
            return -7;
    }

    switch (reqType) {
        case 1:
            if (respLen != 1000) {
                if (copyOut != NULL) *copyOut = 1;
                return 0x101;
            }
            return -5;
        case 2:
        case 4:
            if (respLen == 1000) return -5;
            if (respLen == 1001) return -3;
            if (respLen == 1003) return 0;
            return respLen == 1002 ? -6 : 1;
        case 3:
            if (respLen != 1000) {
                if (copyOut != NULL) *copyOut = 1;
                return 4;
            }
            return -5;
        case 5:
            if (respLen != 1000) {
                if (copyOut != NULL) *copyOut = 1;
                return respLen;
            }
            return -5;
        default:
            return -2;
    }
}

extern "C" int callBackSecureSimLock(HRilClient /*handle*/, const void* data, size_t datalen) {
    RespLen = static_cast<int>(datalen);
    if (datalen > 0 && data != NULL) {
        size_t copyLen = datalen < 0x1d6 ? datalen : 0x1d6;
        memcpy(BufferTemp, data, copyLen);
    }
    condition = 0;
    return 0;
}

extern "C" int ModemAPI_Send_request(HRilClient client, void* payload, void* /*unused*/,
                                     int payload_len, int req_type) {
    char data[0x1d6] = {0};

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return -1;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return -1;
    }

    if (req_type < 1 || req_type > 5) {
        return -2;
    }

    char prop[PROPERTY_VALUE_MAX] = {0};
    property_get("ro.csc.sales_code", prop, "");
    RLOGD("Salescode : %s", prop);

    if (strcmp(prop, "AIO") == 0 || strcmp(prop, "ATT") == 0) {
        property_get("ro.product.model", prop, "");
        if (strcmp(prop, "SM-A015AZ") != 0 && strcmp(prop, "SM-A015A") != 0 &&
            strcmp(prop, "SM-A102U") != 0 && strcmp(prop, "SM-A115AZ") != 0 &&
            strcmp(prop, "SM-A115AP") != 0) {
            RLOGE("%s: Not Supported.", __FUNCTION__);
            return -2;
        }
        RLOGD("ATT/AIO unlock");
    } else if (strcmp(prop, "TMB") != 0 && strcmp(prop, "TMK") != 0 && strcmp(prop, "ASR") != 0) {
        RLOGE("%s: Not Supported.", __FUNCTION__);
        return -2;
    }

    if (payload_len < 0 || payload_len >= 0x1d2) {
        RLOGE("%s: Invalid payload_length.", __FUNCTION__);
        return -1;
    }

    const int totalLen = payload_len + 5;
    data[0] = OEM_FUNC_MISC;
    data[1] = OEM_MISC_SECURE_SIM_LOCK;
    data[2] = static_cast<char>((totalLen >> 8) & 0xff);
    data[3] = static_cast<char>(totalLen & 0xff);
    data[4] = static_cast<char>(req_type);
    if (payload_len > 0 && payload != NULL) {
        memcpy(data + 5, payload, payload_len);
    }

    RegisterRequestCompleteHandler(client, REQ_SECURE_SIM_LOCK, callBackSecureSimLock);

    int ret = SendOemRequestHookRaw(client, REQ_SECURE_SIM_LOCK, data, totalLen);
    if (ret != RIL_CLIENT_ERR_SUCCESS) {
        RegisterRequestCompleteHandler(client, REQ_SECURE_SIM_LOCK, callBackSecureSimLock);
    }

    while (condition != 0) {
        usleep(500000);
    }
    condition = 1;

    int copyOut = 0;
    int result = ConvertReturnValue(RespLen, ret, req_type, &copyOut);
    if (copyOut != 0 && payload != NULL && result > 0 &&
        static_cast<size_t>(result) <= sizeof(BufferTemp)) {
        memcpy(payload, BufferTemp, result);
    }

    RLOGD("%s: return value %d", __FUNCTION__, result);
    return result;
}
/**
 * @fn  int InvokeOemRequestHookRaw(HRilClient client, char *data, size_t len)
 *
 * @params  client: Client handle.
 *          data: Request data.
 *          len: Request data length.
 *
 * @return  0 for success or error code. On receiving RIL_CLIENT_ERR_AGAIN,
 *          caller should retry.
 */
extern "C" int InvokeOemRequestHookRaw(HRilClient client, char* data, size_t len) {
    RilClientPrv* client_prv;

    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    client_prv = (RilClientPrv*)(client->prv);

    if (client_prv->sock < 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        return RIL_CLIENT_ERR_CONNECT;
    }

    return SendOemRequestHookRaw(client, REQ_OEM_HOOK_RAW, data, len);
}

extern "C" int SetClientData(HRilClient client, void* data) {
    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return RIL_CLIENT_ERR_INVAL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    client_prv->client_data = data;
    return 1;
}

extern "C" void* GetClientData(HRilClient client) {
    if (client == NULL || client->prv == NULL) {
        RLOGE("%s: Invalid client %p", __FUNCTION__, client);
        return NULL;
    }

    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    return client_prv->client_data;
}

static int SendOemRequestHookRaw(HRilClient client, int req_id, char* data, size_t len) {
    Parcel p;
    RilClientPrv* client_prv = (RilClientPrv*)(client->prv);
    uint32_t token = 0;
    uint32_t header = 0;
    int ret = 0;
    int result = RIL_CLIENT_ERR_SUCCESS;

    pthread_mutex_lock(&client_prv->tx_mutex);

    if (client_prv->b_connect == 0) {
        RLOGE("%s: Not connected.", __FUNCTION__);
        pthread_mutex_unlock(&client_prv->tx_mutex);
        return RIL_CLIENT_ERR_CONNECT;
    }

    token = AllocateToken(client_prv);
    if (token == 0) {
        RLOGE("%s: No token.", __FUNCTION__);
        pthread_mutex_unlock(&client_prv->tx_mutex);
        return RIL_CLIENT_ERR_AGAIN;
    }

    if (RecordReqHistory(client_prv, token, req_id) != RIL_CLIENT_ERR_SUCCESS) {
        result = RIL_CLIENT_ERR_UNKNOWN;
        goto error;
    }

    p.writeInt32(REQ_OEM_HOOK_RAW);
    p.writeInt32(token);
    p.writeInt32(len);
    p.write((void*)data, len);

    header = htonl(p.dataSize());

    RLOGV("%s(): token = %u", __FUNCTION__, token);

    ret = blockingWrite(client_prv->sock, &header, sizeof(header));
    if (ret < 0) {
        Disconnect_RILD(client);
        RLOGE("%s: send request header failed. (%d)", __FUNCTION__, ret);
        result = RIL_CLIENT_ERR_UNKNOWN;
        goto error;
    }

    ret = blockingWrite(client_prv->sock, p.data(), p.dataSize());
    if (ret < 0) {
        Disconnect_RILD(client);
        RLOGE("%s: send request data failed. (%d)", __FUNCTION__, ret);
        result = RIL_CLIENT_ERR_UNKNOWN;
        goto error;
    }

    pthread_mutex_unlock(&client_prv->tx_mutex);
    return RIL_CLIENT_ERR_SUCCESS;

error:
    FreeToken(client_prv, token);
    ClearReqHistory(client_prv, token);
    pthread_mutex_unlock(&client_prv->tx_mutex);
    return result;
}

static void* RxReaderFunc(void* param) {
    constexpr short kPollEvents = POLLIN | POLLPRI | POLLERR | POLLHUP | POLLNVAL;
    RilClientPrv* client_prv = (RilClientPrv*)param;
    void* p_record = NULL;
    size_t recordlen = 0;

    if (client_prv == NULL) {
        return NULL;
    }

    while (client_prv->b_connect) {
        struct pollfd fds[2];
        fds[0].fd = client_prv->sock;
        fds[0].events = kPollEvents;
        fds[0].revents = 0;
        fds[1].fd = client_prv->pipefd[0];
        fds[1].events = kPollEvents;
        fds[1].revents = 0;

        if (poll(fds, 2, -1) <= 0) {
            continue;
        }

        if (fds[0].revents & kPollEvents) {
            int ret = 0;
            bool eos = false;

            while (client_prv->p_rs != NULL) {
                ret = record_stream_get_next(client_prv->p_rs, &p_record, &recordlen);
                if (ret == 0 && p_record == NULL) {
                    eos = true;
                    break;
                }
                if (ret < 0) {
                    break;
                }
                int n = processRxBuffer(client_prv, p_record, recordlen);
                if (n != RIL_CLIENT_ERR_SUCCESS) {
                    RLOGE("%s: processRXBuffer returns %d", __FUNCTION__, n);
                }
            }

            if (eos || (errno != EINTR && errno != EAGAIN)) {
                int old_sock = client_prv->sock;
                if (old_sock > 0) {
                    close(old_sock);
                    close(client_prv->pipefd[0]);
                    close(client_prv->pipefd[1]);
                    client_prv->sock = -1;
                    client_prv->b_connect = 0;
                    pthread_detach(pthread_self());
                }
                if (client_prv->p_rs != NULL) {
                    record_stream_free(client_prv->p_rs);
                    client_prv->p_rs = NULL;
                }
                if (client_prv->err_cb != NULL) {
                    client_prv->err_cb(client_prv->err_cb_data, RIL_CLIENT_ERR_CONNECT);
                }
                if (old_sock > 0) {
                    RilOnUnsolicited unsol_func =
                            FindUnsolHandler(client_prv, RIL_UNSOL_OEM_RIL_RESET);
                    if (unsol_func != NULL) {
                        unsol_func(client_prv->parent, "RIL_RESET", strlen("RIL_RESET"));
                    }
                }
                break;
            }
        }

        if (fds[1].revents & kPollEvents) {
            char end_cmd[10] = {0};
            if (read(client_prv->pipefd[0], end_cmd, sizeof(end_cmd)) > 0) {
                if (client_prv->sock > 0) {
                    RLOGD("%s(): close(%d)", __FUNCTION__, client_prv->sock);
                    close(client_prv->sock);
                    close(client_prv->pipefd[0]);
                    close(client_prv->pipefd[1]);
                    client_prv->sock = -1;
                    client_prv->b_connect = 0;
                }
                if (client_prv->p_rs != NULL) {
                    record_stream_free(client_prv->p_rs);
                    client_prv->p_rs = NULL;
                }
            }
        }
    }

    if (!client_prv->b_connect) {
        if (client_prv->sock > 0) {
            RLOGD("%s(): sock(%d)", __FUNCTION__, client_prv->sock);
            close(client_prv->sock);
            close(client_prv->pipefd[0]);
            close(client_prv->pipefd[1]);
            client_prv->sock = -1;
            client_prv->b_connect = 0;
        }
        if (client_prv->p_rs != NULL) {
            record_stream_free(client_prv->p_rs);
            client_prv->p_rs = NULL;
        }
    }

    return NULL;
}

static int processUnsolicited(RilClientPrv* prv, Parcel& p) {
    int32_t resp_id = 0;
    int32_t len = 0;
    const void* data = NULL;

    if (p.readInt32(&resp_id) != 0) {
        RLOGE("%s: read resp_id failed.", __FUNCTION__);
        return RIL_CLIENT_ERR_IO;
    }

    if (p.readInt32(&len) != 0) {
        len = 0;
    }

    RLOGD("%s(): resp_id (%d), len(%d)", __FUNCTION__, resp_id, len);

    if (len > 0) {
        data = p.readInplace(len);
    }

    RilOnUnsolicited unsol_func = FindUnsolHandler(prv, (uint32_t)resp_id);
    if (unsol_func != NULL) {
        RLOGD("%s(): unsol_func resp_id (%d), len(%d)", __FUNCTION__, resp_id, len);
        unsol_func(prv->parent, data, len);
    }

    return RIL_CLIENT_ERR_SUCCESS;
}

static int processSolicited(RilClientPrv* prv, Parcel& p) {
    int32_t token = 0;
    int32_t err = 0;
    int32_t len = 0;
    int status;
    const void* data = NULL;
    RilOnComplete req_func = NULL;
    uint32_t req_id = 0;

    RLOGV("%s()", __FUNCTION__);

    status = p.readInt32(&token);
    if (status != 0) {
        RLOGE("%s: Read token fail. Status %d", __FUNCTION__, status);
        return RIL_CLIENT_ERR_IO;
    }

    if (IsValidToken(prv, token) == 0) {
        RLOGE("%s: Invalid Token %d", __FUNCTION__, token);
        return RIL_CLIENT_ERR_INVAL;
    }

    req_func = FindReqHandler(prv, token, &req_id);
    FreeToken(prv, token);
    ClearReqHistory(prv, token);

    status = p.readInt32(&err);
    if (status != 0) {
        RLOGE("%s: Read err fail. Status %d", __FUNCTION__, status);
        return RIL_CLIENT_ERR_IO;
    }

    if (err != RIL_CLIENT_ERR_SUCCESS) {
        RLOGE("%s: Error %d", __FUNCTION__, err);
        return err;
    }

    if (p.readInt32(&len) != 0) {
        len = 0;
    }

    if (len > 0) {
        data = p.readInplace(len);
    }

    if (req_func != NULL) {
        if (prv->b_del_handler) {
            prv->b_del_handler = 0;
            RegisterRequestCompleteHandler(prv->parent, req_id, NULL);
        }
        req_func(prv->parent, data, len);
    }

    return RIL_CLIENT_ERR_SUCCESS;
}

static int processRxBuffer(RilClientPrv* prv, void* buffer, size_t buflen) {
    Parcel p;
    int32_t response_type;
    int status;
    int ret = RIL_CLIENT_ERR_SUCCESS;

    acquire_wake_lock(PARTIAL_WAKE_LOCK, RIL_CLIENT_WAKE_LOCK);

    p.setData((uint8_t*)buffer, buflen);

    status = p.readInt32(&response_type);
    RLOGV("%s: status %d response_type %d", __FUNCTION__, status, response_type);

    if (status != 0) {
        ret = RIL_CLIENT_ERR_IO;
        goto EXIT;
    }

    // FOr unsolicited response.
    if (response_type == RESPONSE_UNSOLICITED) {
        ret = processUnsolicited(prv, p);
    }
    // For solicited response.
    else if (response_type == RESPONSE_SOLICITED) {
        ret = processSolicited(prv, p);
        if (ret != RIL_CLIENT_ERR_SUCCESS && prv->err_cb) {
            prv->err_cb(prv->err_cb_data, ret);
        }
    } else {
        ret = RIL_CLIENT_ERR_INVAL;
    }

EXIT:
    release_wake_lock(RIL_CLIENT_WAKE_LOCK);
    return ret;
}

static uint32_t AllocateToken(RilClientPrv* prv) {
    pthread_mutex_lock(&prv->token_mutex);
    uint32_t pool = prv->token_pool;
    if (pool == 0xFFFFFFFF) {
        pthread_mutex_unlock(&prv->token_mutex);
        return 0;
    }

    for (int i = 0; i < TOKEN_POOL_SIZE; i++) {
        uint32_t new_token = 1U << i;
        if ((pool & new_token) == 0) {
            prv->token_pool = pool | new_token;
            pthread_mutex_unlock(&prv->token_mutex);
            return new_token;
        }
    }

    pthread_mutex_unlock(&prv->token_mutex);
    return 0;
}

static void FreeToken(RilClientPrv* prv, uint32_t token) {
    pthread_mutex_lock(&prv->token_mutex);
    prv->token_pool &= ~token;
    pthread_mutex_unlock(&prv->token_mutex);
}

static uint8_t IsValidToken(RilClientPrv* prv, uint32_t token) {
    if (token == 0) {
        return 0;
    }

    pthread_mutex_lock(&prv->token_mutex);
    uint32_t pool = prv->token_pool;
    pthread_mutex_unlock(&prv->token_mutex);

    return (pool & token) == token ? 1 : 0;
}

static int RecordReqHistory(RilClientPrv* prv, int token, uint32_t id) {
    int i = 0;

    RLOGV("[*] %s(): token(%d), ID(%d)\n", __FUNCTION__, token, id);
    for (i = 0; i < TOKEN_POOL_SIZE; i++) {
        if (prv->history[i].token == 0) {
            prv->history[i].token = token;
            prv->history[i].id = id;

            RLOGV("[*] %s(): token(%d), ID(%d)\n", __FUNCTION__, token, id);

            return RIL_CLIENT_ERR_SUCCESS;
        }
    }

    RLOGE("%s: No free record for token %d", __FUNCTION__, token);

    return RIL_CLIENT_ERR_RESOURCE;
}

static void ClearReqHistory(RilClientPrv* prv, int token) {
    int i = 0;

    RLOGV("[*] %s(): token(%d)\n", __FUNCTION__, token);
    for (i = 0; i < TOKEN_POOL_SIZE; i++) {
        if (prv->history[i].token == token) {
            memset(&(prv->history[i]), 0, sizeof(ReqHistory));
            break;
        }
    }
}

static RilOnUnsolicited FindUnsolHandler(RilClientPrv* prv, uint32_t id) {
    int i;

    // Search unsolicited handler table.
    for (i = 0; i < REQ_POOL_SIZE; i++) {
        if (prv->unsol_handlers[i].id == id) return prv->unsol_handlers[i].handler;
    }

    return (RilOnUnsolicited)NULL;
}

static RilOnComplete FindReqHandler(RilClientPrv* prv, int token, uint32_t* id) {
    RLOGV("%s(): token(%d)", __FUNCTION__, token);

    for (int i = 0; i < TOKEN_POOL_SIZE; i++) {
        if (prv->history[i].token == token) {
            for (int j = 0; j < REQ_POOL_SIZE; j++) {
                if (prv->req_handlers[j].id == prv->history[i].id) {
                    *id = prv->req_handlers[j].id;
                    return prv->req_handlers[j].handler;
                }
            }
        }
    }

    return NULL;
}

static int blockingWrite(int fd, const void* buffer, size_t len) {
    size_t writeOffset = 0;
    const uint8_t* toWrite;
    ssize_t written = 0;

    if (fd < 0 || buffer == NULL) {
        return -1;
    }

    toWrite = (const uint8_t*)buffer;

    while (writeOffset < len) {
        do {
            written = write(fd, toWrite + writeOffset, len - writeOffset);
        } while (written < 0 && errno == EINTR);

        if (written >= 0) {
            writeOffset += written;
        } else {
            RLOGE("RIL Response: unexpected error on write errno:%d", errno);
            return -1;
        }
    }

    return 0;
}

}  // namespace android

// end of file
