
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


  void loop();
  void begin(Client *client, const char *_host, uint16_t _port);
  // Largest frame this client receives; larger ones are skipped (onError: CongPacket::OVER_SIZE).
  // The size is sent to the server with CID_REQ, so call it before begin().
  void setRxBuffer(size_t size);
  void write(const uint8_t *buffer, uint32_t size);
  void send(const uint8_t *buffer, uint32_t size);
  void send_enc_mode(const uint8_t *buffer, uint32_t size);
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
  void signal(const char *tag);
  void signal(const char *tag, const char *data);
  void signal(const char *tag, const char *data1, const char *data2);
  void signal(const char *tag, const uint8_t *data, uint32_t dataLen);
  void signal_e2e(const char *tag, const uint8_t *data, uint32_t dataLen, const char *dataKey);
  void signal2(const char *target, const char *topic, const char *data);
  void signal2(const char *target, const char *topic, const char *data1, const char *data2);
  void signal2(const char *target, const char *topic, const uint8_t *data, uint32_t dataLen);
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
  void sendTagPacket(uint8_t msgType, const char *tag);
  void (*messageCallback)(char *, uint8_t, uint8_t *, size_t) = nullptr;
  void (*readyCallback)(void) = nullptr;
  void (*errorCallback)(uint8_t) = nullptr;
  void (*logCallback)(const char *) = nullptr;
  // Set by setLog(): a sketch that never calls it does not link the formatter.
  void (*logFormatter)(void (*)(const char *), const char *, va_list) = nullptr;
};

#endif
