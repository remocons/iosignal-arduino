
#ifndef IOSignal_h
#define IOSignal_h

#include <Arduino.h>
#include <CongPacket.h>
#include "Boho.h" // Boho on Ascon (NIST SP 800-232), part of this library since 10.0.0
#include "Client.h"
#include <stdarg.h>

// Log texts stay in flash on AVR (an UNO has 2 KB of RAM); elsewhere they are plain strings.
#if defined(__AVR__)
#include <avr/pgmspace.h>
#define IOS_TEXT(s) PSTR(s)
// A log line with a hint: an Uno sketch has no flash to spare for the hint.
#define IOS_HINT(text, hint) PSTR(text)
#else
#define IOS_TEXT(s) (s)
#define IOS_HINT(text, hint) (text hint)
#endif

#define DEFAULT_TX_BUF_SIZE 50
#define DEFAULT_RX_BUF_SIZE 80 // used by begin() when setRxBuffer() was not called
// A connection that gets no server hello in this time is dropped and retried (wrong port, other service).
#define SERVER_HELLO_TIMEOUT_MS 10000
#define RECONNECT_WAIT_MS 3000 // between a lost connection (or a failed attempt) and the next attempt
// After a PING: with no PONG from the server in this time the connection is dropped and opened again.
// A lost Wi-Fi link can leave it looking connected. Only a PONG answers: other messages show that the
// server reaches this board, not that this board reaches the server.
#define PONG_TIMEOUT_MS 15000
// A PING goes out when nothing was received for pingPeriod, and also this long after the last PING
// when the sketch sent something since then, even while messages keep coming in. On weak Wi-Fi
// commands may arrive while the board's replies ($state) are stuck; this notices it.
#define ACTIVE_PING_MS 20000
#define MAX_CID_LEN 12
#define MAX_REASON_LEN 32

# define IO_CONNECTING    0  // JS
# define IO_OPEN          1
# define IO_SERVER_READY  10
# define IO_AUTH_REQ      11
# define IO_AUTH_RES      12
# define IO_AUTH_FAIL     13
# define IO_AUTH_CLEAR    14

# define IO_CID_REQ       17
# define IO_CID_RES       18
# define IO_READY         19
# define IO_CLOSING       2  // JS
# define IO_CLOSED        3
# define IO_STOP          4
# define IO_REDIRECTING   5

// onError() code: the server skipped a message larger than this board's RX buffer. Its size is in
// io.rxSkippedSize. Only with setCaps(IOSignal::CAP_RX_SKIP_NOTICE).
# define IO_ERR_RX_SKIPPED 20

class IOSignal final : public Boho
{
public:
  IOSignal(void);
  ~IOSignal();

  enum MsgType : uint8_t
  {
    /* ###############
     * Not recommended 0~127dec.
     * 0~31: control code
     * 32~126: ascii charactor
     * 127: DEL
     */

    ADMIN_REQ = 0xA0,
    ADMIN_RES = 0xA1,

    // B. Boho is using Bx.

    // C. IOSignal status contorl.
    SERVER_READY = 0xC0,
    CID_REQ = 0xC1,
    CID_RES = 0xC2,
    // 0xC3: QUOTA_LEVEL before 9.0, not reused.
    AUTH_CLEAR = 0xC4,
    SERVER_REDIRECT = 0xC5,
    QUOTA = 0xC6, // u32 LE maxMessageBytes; ignored (the RX buffer size is sent in CID_REQ)
    SERVER_CAPS = 0xC8, // u32 LE: the capabilities the server agreed to, before CID_RES
    RX_SKIPPED = 0xC9,  // u32 LE: size of a message the server did not send (over our RX buffer)
    CID_KEY = 0xCA,     // id 6 bytes, key 22 bytes: resume ID and key of this anonymous CID (CAP_RESUME)
    // ..
    LOOP = 0xCB,
    ECHO = 0xCC,
    PING = 0xCD,
    PONG = 0xCE,
    CLOSE = 0xCF,
    // ~CF

    // D. IOSignal data signaling
    SIGNAL = 0xD0,
    SIGNAL_REQ = 0xD1,
    SIGNAL_E2E = 0xD2,
    SUBSCRIBE = 0xD3,
    SUBSCRIBE_REQ = 0xD4,
    UNSUBSCRIBE = 0xD5,
    SERVER_SIGNAL = 0xD6,
    SIGNAL_FROM = 0xD7, // a direct SIGNAL with the sender's CID in front
    SIGNAL_RES = 0xD8,  // the answer to SIGNAL_REQ: mid u16, code u8, count u16
    // ..
    IAM = 0xD9,
    IAM_RES = 0xDA,
    //..
    SET = 0xDB, // setting server database.
    RESPONSE_CODE = 0xDC,
    RESPONSE_MBP = 0xDD,
    REQUEST = 0xDE,
    RESPONSE = 0xDF,
    // ~DF

    // F. Framing Flow control related framing protocol.(CongPacket)
    FLOW_MODE = 0xF0,
    WAIT = 0xF1,
    RESUME = 0xF2,
 
    SERVER_REQ_CLOSE = 0xFA,
    TIME_OUT = 0xFD,
    OVER_SIZE = 0xFE,
    OVER_FLOW = 0xFF
  };

  enum PAYLOAD_TYPE : uint8_t
  {
    EMPTY = 0,
    TEXT = 1,
    BINARY = 2,
    OBJECT = 3, // one stringify able object. no buffer.
    MJSON = 4,  // multiple stringify able obejct.  JSON string. with top levle array , no buffer
    MBA = 5     // can contains buffer.
  };

  enum ENC_MODE : uint8_t
  {
    NO = 0,
    YES = 1,
    AUTO = 2
  };

  // Optional protocol features, asked with setCaps() and agreed by the server (io.caps, can()).
  enum CAPS : uint8_t
  {
    CAP_SIGNAL_RESULT = 1,  // deliver() and onResult()
    CAP_SENDER = 2,         // io.from: who sent a direct '@topic' message
    CAP_RX_SKIP_NOTICE = 4, // onError(IO_ERR_RX_SKIPPED) and io.rxSkippedSize
    CAP_RESUME = 8          // an anonymous board keeps its CID over a reconnect (io.resumed)
  };

  // The code given to the onResult() callback.
  enum SIGNAL_CODE : uint8_t
  {
    SIGNAL_OK = 0,            // handed to `count` connections
    SIGNAL_NO_TARGET = 1,     // no such CID online (or it does not accept this sender)
    SIGNAL_NO_SUBSCRIBER = 2, // nobody subscribes to the channel
    SIGNAL_TOO_BIG = 3,       // larger than the receiver's limit
    SIGNAL_RATE_LIMITED = 4,
    SIGNAL_DENIED = 5,
    SIGNAL_BAD_TAG = 6
  };


  void loop();
  void begin(Client *client, const char *_host, uint16_t _port);
  // Largest frame this client receives; larger ones are skipped (onError: CongPacket::OVER_SIZE).
  // The size is sent to the server with CID_REQ, so call it before begin().
  void setRxBuffer(size_t size);
  // Caps = capabilities: asks the server for optional features (CAP_* values, combined with |).
  // A feature is on only when the server agrees: see can(). Call it before begin().
  // Without it nothing is asked and the receiving code for these features is not linked.
  // What the server agreed to is in io.caps once the connection is ready (0 with an older server).
  void setCaps(uint32_t caps);
  bool can(uint32_t cap) const { return (caps & cap) != 0; }
  void write(const uint8_t *buffer, uint32_t size);
  bool send(const uint8_t *buffer, uint32_t size);
  bool send_enc_mode(const uint8_t *buffer, uint32_t size);
  void ping();
  void pong();
  void login(const char *auth_id, const char *auth_key);
  void auth(const char *auth_id, const char *auth_key);
  void auth(const char *auth_id_key);
  uint8_t useAuth = false;
  void subscribe(const char *tag);
  // Stops receiving a tag subscribed with subscribe(). Comma-separated tags are allowed.
  // An empty tag unsubscribes from everything.
  void unsubscribe(const char *tag = "");
  // signal(), signal2() and signal_e2e() return true when the message was handed to the connection,
  // false when it was dropped here (not ready, too long, out of memory, a failed write). Nothing is
  // queued for later, and true does not mean that anyone received it.
  bool signal(const char *tag);
  bool signal(const char *tag, const char *data);
  bool signal(const char *tag, const char *data1, const char *data2);
  bool signal(const char *tag, const uint8_t *data, uint32_t dataLen);
  bool signal_e2e(const char *tag, const uint8_t *data, uint32_t dataLen, const char *dataKey);
  bool signal2(const char *target, const char *topic, const char *data);
  bool signal2(const char *target, const char *topic, const char *data1, const char *data2);
  bool signal2(const char *target, const char *topic, const uint8_t *data, uint32_t dataLen);
  // deliver(): signal() with the server's answer. Returns the message ID (never 0) that onResult()
  // gets with the answer, or 0 when nothing was sent: not ready, CAP_SIGNAL_RESULT not agreed
  // (see setCaps()), or dropped here like signal(). Requests are not remembered: an answer that
  // never comes (connection lost) is not reported, so use your own timeout if you need one.
  uint16_t deliver(const char *tag);
  uint16_t deliver(const char *tag, const char *data);
  uint16_t deliver(const char *tag, const uint8_t *data, uint32_t dataLen);
  // code is a SIGNAL_CODE; count is the number of connections the message was handed to
  // (SIGNAL_OK only). Handed over by the server does not mean that a device acted on it.
  void onResult(void (*resultCallback)(uint16_t mid, uint8_t code, uint16_t count));
  void onMessage(void (*messageCallback)(char *, uint8_t, uint8_t *, size_t));
  void onReady(void (*readyCallback)(void));
  void onError(void (*errorCallback)(uint8_t));
  // Optional user-visible log, e.g. io.setLog([](const char *m) { Serial.println(m); });
  void setLog(void (*logCallback)(const char *));
  void close(uint8_t reason);
  void clear(void);

  uint8_t _buffer[DEFAULT_TX_BUF_SIZE];
  char cid[MAX_CID_LEN + 1] = {0};
  char lastReason[MAX_REASON_LEN + 1] = {0}; // server reason of the last AUTH_CLEAR
  // Capabilities agreed on this connection (CAP_* bits). 0 until the server answers, after a
  // disconnect, and always with a server that does not know capabilities.
  uint8_t caps = 0;
  // The sender's CID while onMessage() runs for a direct '@topic' message (CAP_SENDER agreed).
  // An empty string at any other time, never nullptr. The text is gone when the callback returns:
  // copy it to keep it.
  const char *from = "";
  uint32_t rxSkippedSize = 0; // size of the last message the server skipped (IO_ERR_RX_SKIPPED)
  // True when this connection took back the anonymous CID of the one before it (CAP_RESUME agreed
  // then): io.cid is unchanged and apps that subscribed to its tags still receive them. Set before
  // onReady() runs. The key is kept in RAM only: a board that restarts gets a new CID.
  bool resumed = false;
  uint32_t pingPeriod = 50;  // seconds
  uint8_t encMode = ENC_MODE::AUTO;
  uint8_t state;

  CongPacket cong;
  Client *client = nullptr;
  const char *_host = nullptr;
  uint16_t _port = 55488L;
  uint32_t openedAt = 0;          // millis() when the TCP connection opened
  uint32_t lastRxMs = 0;          // millis() when the last message arrived
  uint32_t pingSentMs = 0;        // millis() of the last PING (or of connecting)
  bool pingPending = false;       // a PING is waiting for its PONG
  bool sentSinceAck = false;      // something besides PING/PONG went out since the last PONG
  uint32_t retryAt = 0;           // millis() when the connection was found closed, or of the last attempt
  bool connectFailLogged = false; // one log line per run of failed connects
  // printf-style log line for setLog(); format is IOS_TEXT(...). Does nothing without a log callback.
  void logLine(const char *format, ...);

private:
  uint8_t* _rx_buffer = nullptr;
  void sendCidReq();
  uint16_t deliverPacket(const char *tag, uint8_t payloadType, const uint8_t *data, uint32_t dataLen);
  // Reads SERVER_CAPS, RX_SKIPPED, SIGNAL_RES and SIGNAL_FROM. Only setCaps() refers to it, so a
  // sketch that asks for no capability does not link it.
  static void handleCapsMessage(IOSignal *io, uint8_t *message, uint32_t len);
  void (*capsHandler)(IOSignal *, uint8_t *, uint32_t) = nullptr;
  void (*resultCallback)(uint16_t, uint8_t, uint16_t) = nullptr;
  uint8_t wantCaps = 0; // asked with setCaps()
  // Resume (CAP_RESUME): allocated by setCaps(), so a sketch that does not ask pays 2 bytes.
  // [0] flags (RESUME_*), [1..6] the ID, [7..29] the key and its NUL.
  uint8_t *_resume = nullptr;
  enum : uint8_t { RESUME_HAS_KEY = 1, RESUME_SENT = 2, RESUME_OK = 4 };
  enum : uint8_t { RESUME_HELLO, RESUME_AUTH_RES, RESUME_AUTH_FAIL };
  // The resume steps of the login messages; true when the message was used up here.
  static bool handleResume(IOSignal *io, uint8_t step, uint8_t *message, uint32_t len);
  bool (*resumeHandler)(IOSignal *, uint8_t, uint8_t *, uint32_t) = nullptr;
  uint16_t lastMid = 0; // message ID of the last deliver()
  void sendTagPacket(uint8_t msgType, const char *tag);
  void (*messageCallback)(char *, uint8_t, uint8_t *, size_t) = nullptr;
  void (*readyCallback)(void) = nullptr;
  void (*errorCallback)(uint8_t) = nullptr;
  void (*logCallback)(const char *) = nullptr;
  // Set by setLog(): a sketch that never calls it does not link the formatter.
  void (*logFormatter)(void (*)(const char *), const char *, va_list) = nullptr;
};

#endif
