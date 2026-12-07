
#include "IOSignal.h"
#include <Arduino.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include "Client.h"

IOSignal::IOSignal()
{
  // The clock (BohoClock) and cong (CongPacket) are already zeroed by their own constructors.
  state = IO_CLOSED;
}


void IOSignal::loop()
{
  if (!client) return;
  // Stopped by the server (AUTH_CLEAR). Call auth() and begin() again to restart.
  if (state == IO_STOP) return;
  refreshTime();

  if( !this->client->connected()){
      // Not delay(): the sketch's own loop (buttons, sensors) keeps running until the next attempt,
      // RECONNECT_WAIT_MS after the connection was lost or the last attempt failed.
      if (state != IO_CLOSED) {
        state = IO_CLOSED;
        clear();
        retryAt = millis();
      }
      if (millis() - retryAt < RECONNECT_WAIT_MS) return;
      retryAt = millis();
      clear();
      if(this->client->connect( _host , _port) ){
        state = IO_OPEN;
        openedAt = millis();
        lastRxMs = pingSentMs = openedAt;
        pingPending = sentSinceAck = false;
        connectFailLogged = false;
      } else if (!connectFailLogged) {
        connectFailLogged = true;
        logLine(IOS_TEXT("[IOSignal] cannot connect to %s:%u"), _host ? _host : "", (unsigned)_port);
      }
      return;
  }

  // Connected, but the server never said hello: not an IOSignal TCP port (a web or WebSocket port,
  // another service). Drop it and retry instead of waiting forever.
  if (state == IO_OPEN && millis() - openedAt > SERVER_HELLO_TIMEOUT_MS) {
    logLine(IOS_HINT("[IOSignal] no reply from %s:%u in 10 s.", " Is it the IOSignal TCP port?"), _host ? _host : "", (unsigned)_port);
    this->client->stop();
    state = IO_CLOSED;
    return;
  }

  // No PONG since our PING: the connection is dead (or one way is) although it still looks
  // connected. Drop it; the next loop() connects again.
  if (pingPending && millis() - pingSentMs > PONG_TIMEOUT_MS) {
#if !defined(__AVR__) // an Uno sketch has no flash to spare for this line; the reconnect shows in the sketch's own log
    logLine(IOS_TEXT("[IOSignal] no reply from %s:%u: reconnecting."), _host ? _host : "", (unsigned)_port);
#endif
    pingPending = false;
    this->client->stop();
    state = IO_CLOSED;
    return;
  }

  // Quiet for pingPeriod (sending does not show the server is there), or sent something with no
  // PONG for ACTIVE_PING_MS (receiving does not show the server gets what this board sends).
  if (!pingPending && (millis() - lastRxMs > pingPeriod * 1000UL ||
                       (sentSinceAck && millis() - pingSentMs > ACTIVE_PING_MS)))
  {
    ping();
    if (state == IO_CLOSED) return; // the write failed
    pingSentMs = millis();
    pingPending = true;
  }

  cong.run();
  if (cong._skipped) {
    cong._skipped = false;
    logLine(IOS_TEXT("[IOSignal] RX frame larger than the RX buffer: skipped."));
    if (errorCallback) errorCallback(CongPacket::OVER_SIZE);
  }
  if(cong._state >= 250){
    if (errorCallback) {
        errorCallback(cong._state);
    }
    close( cong._state);
    this->client->stop();
    state = IO_CLOSED;
    return;
  } 
  
  if (!cong.ready()) return;
  if (!cong._buffer || !cong._payloadLength) { cong.clear(); return; }

  lastRxMs = millis();

  uint8_t *tmpbuf = NULL;
  uint32_t len = cong._payloadLength;
  uint8_t *message = (uint8_t *)cong._buffer;

  if (message[0] == Boho::MsgType::ENC)
  {
    tmpbuf = (uint8_t *)dynamic_alloc(len);

    if (tmpbuf == NULL)
    {
      cong.clear();
      return;
    }

    uint32_t decLen = 0;
    if (decrypt_session(tmpbuf, (uint8_t *)cong._buffer, len, decLen) && decLen)
    {
      message = tmpbuf;
      len = decLen;
    }
    else
    {
      if (tmpbuf != NULL) free(tmpbuf);
      cong.clear(); 
      return;
    }
  }
  else if (message[0] == Boho::MsgType::ENC_E2E)
  {
    /*
    !! End to End Encryption Message decryption.
    ** payload is enc_pack.
    ** application should decrypt payload with e2e key. use decrypt_e2e()
    */

    // Serial.println(F(">> E2"));
    if (len < MetaSize_ENC) { cong.clear(); return; }
    u32buf4 headerSize;
    memcpy(headerSize.buf, cong._buffer + 1, 4);
    const uint32_t encHeaderSize = headerSize.u32;
    // The body (an ENC_PACK) is read by the sketch with decrypt_e2e().
    if (encHeaderSize < 3 || encHeaderSize > len - MetaSize_ENC ||
        len - MetaSize_ENC - encHeaderSize < MetaSize_ENC_PACK) {
      cong.clear(); return;
    }
    tmpbuf = (uint8_t *)dynamic_alloc(encHeaderSize);

    if (tmpbuf == NULL)
    {
      cong.clear();
      return;
    }

    uint32_t decLen = 0;
    if (decrypt_session(tmpbuf, (uint8_t *)cong._buffer, len, decLen) &&
        decLen == encHeaderSize && tmpbuf[0] == MsgType::SIGNAL_E2E &&
        (uint32_t)tmpbuf[1] + 3 == decLen)
    {
      memcpy(cong._buffer + 21, tmpbuf, encHeaderSize);
      message = cong._buffer + 21;
      len = len - 21;
    }
    else
    {
      if (tmpbuf != NULL) free(tmpbuf);
      cong.clear();
      return;  
    }
  }

  uint8_t hd = message[0];

  switch (hd)
  {
  case MsgType::PING:
  {
    pong();
    break;
  }

  case MsgType::PONG:
  {
    // Only a PONG answers our PING (see PONG_TIMEOUT_MS).
    pingPending = sentSinceAck = false;
    break;
  }

  case MsgType::SIGNAL_E2E:
  case MsgType::SIGNAL:
  {
    if (len < 3 || (uint32_t)message[1] > len - 3) break;
    const uint8_t tagLen = message[1];
    const uint32_t payloadLen = len - (tagLen + 3);
    uint8_t payloadType = message[2 + tagLen];

    char *tagStr = (char *)message + 2;
    message[2 + tagLen] = 0; // add null string. end of tagStr string.
    // The server already removes the destination CID from direct signals.
    // Preserve publisher CIDs on subscribed signals, including self-subscriptions.
    if (messageCallback)
      messageCallback(tagStr, payloadType, message + 3 + tagLen, payloadLen);
    break;
  }

  case MsgType::CID_RES:
  {
    if (len > 1 && len - 1 <= MAX_CID_LEN)
    {
      memcpy(cid, message + 1, len - 1);
      cid[len - 1] = 0;
      state = IO_READY;
      resumed = _resume && (_resume[0] & RESUME_OK);
    }
    else
    {
      // Serial.println(F("-- ERR: CID_RES SIZE LIMIT"));
      break;
    }

    if (readyCallback)
      readyCallback();
    break;
  }

  case Boho::MsgType::SERVER_TIME_NONCE:
  {
    if (len != MetaSize_SERVER_TIME_NONCE) break;
    u16buf2 ms;
    memcpy(ms.buf, message + 5, 2);
    if (ms.u16 >= 1000) break;
    state = IO_SERVER_READY;
    if (useAuth)
    {
      uint8_t authPack[MetaSize_AUTH_REQ];
      size_t auth_len = auth_req(authPack, message, len);
      if (auth_len) send(authPack, auth_len);
    }
    else if (resumeHandler && resumeHandler(this, RESUME_HELLO, message, len))
    {
      // a resume login went out; CID_REQ follows its answer
    }
    else
    {
      setClientTimeToServerTime(message, len);
      sendCidReq();
    }
    break;
  }

  case MsgType::AUTH_CLEAR:
  {
    // e.g. replaced by a duplicate login. Forget the credentials and stay stopped
    // instead of reconnecting anonymously.
    size_t reasonLen = 0;
    for (uint32_t i = 1; i < len && reasonLen < MAX_REASON_LEN; i++)
    {
      char c = (char)message[i];
      if (c < 0x20 || c > 0x7e) break;
      lastReason[reasonLen++] = c;
    }
    lastReason[reasonLen] = 0;
    useAuth = false;
    clearAuth(); // Boho::clearAuth()
    if (tmpbuf != NULL) free(tmpbuf);
    close(MsgType::AUTH_CLEAR);
    this->client->stop();
    state = IO_STOP;
    if (reasonLen) logLine(IOS_TEXT("[IOSignal] AUTH_CLEAR: %s connection stopped."), lastReason);
    else logLine(IOS_TEXT("[IOSignal] AUTH_CLEAR: no reason connection stopped."));
    if (errorCallback) {
        errorCallback( IO_AUTH_CLEAR);
    }
    return;
  }

  case MsgType::SERVER_REDIRECT:
  {
    if( len == 7){  // 1 MsgType, ip4, port2 
      state = IO_REDIRECTING;
      close(MsgType::SERVER_REDIRECT);
  
      uint16_t port = (message[5] << 8 ) + message[6];
      if( this->client->connect( IPAddress(message[1], message[2], message[3], message[4]), port ) ){
        state = IO_OPEN;
        openedAt = millis();
        lastRxMs = pingSentMs = openedAt;
        pingPending = sentSinceAck = false;
      }
      if (tmpbuf != NULL) free(tmpbuf);
      return;

    }else{
      break;
    }
  }

  case Boho::MsgType::AUTH_RES:
  {
    if (resumeHandler && resumeHandler(this, RESUME_AUTH_RES, message, len)) break;
    state = IO_AUTH_RES;
    if (verify_auth_res(message, len))
    {
      // Serial.println(F(">> AUTH_RES"));
      sendCidReq();
    }
    else
    {
      isAuthorized = false;
      state = IO_AUTH_FAIL;
      logLine(IOS_HINT("[IOSignal] server reply to the device key did not verify at %s:%u.", " Wrong server for this key?"), _host ? _host : "", (unsigned)_port);
      if (errorCallback) {
          errorCallback( IO_AUTH_FAIL);
      }
      // Serial.println(F(">> WRONG SERVER AUTH_RES"));
    }
    break;
  }

  case Boho::MsgType::AUTH_FAIL:
    if (resumeHandler && resumeHandler(this, RESUME_AUTH_FAIL, message, len)) break;
    isAuthorized = false;
    state = IO_AUTH_FAIL;
    logLine(IOS_HINT("[IOSignal] device key refused by %s:%u.", " Is the key registered on this server?"), _host ? _host : "", (unsigned)_port);
    // Serial.println(F(">> AUTH_FAIL"));
    if (errorCallback) {
        errorCallback( IO_AUTH_FAIL);
    }
    break;

  default:
    // Capability messages, when the sketch called setCaps().
    if (capsHandler) capsHandler(this, message, len);
    break;
  }

  if (tmpbuf != NULL) free(tmpbuf);
  cong.clear();
  return;
}


// The 128-byte line lives on the stack only while a line is written. Log lines use only %s (a RAM
// string), %u (unsigned int) and %%. A small formatter instead of vsnprintf keeps printf out of AVR
// builds. The format is in flash on AVR (IOS_TEXT/IOS_HINT). Only setLog() refers to this function,
// so a sketch without a log does not link it (about 400 bytes of flash on an Uno).
static void formatLog(void (*logCallback)(const char *), const char *format, va_list args)
{
  char line[128];
  size_t n = 0;
#if defined(__AVR__)
#define IOS_FMT_CHAR(p) ((char)pgm_read_byte(p))
#else
#define IOS_FMT_CHAR(p) (*(p))
#endif
  for (const char *p = format; IOS_FMT_CHAR(p) && n < sizeof(line) - 1; p++) {
    char c = IOS_FMT_CHAR(p);
    if (c != '%') { line[n++] = c; continue; }
    c = IOS_FMT_CHAR(++p);
    if (c == 's') {
      const char *s = va_arg(args, const char *);
      while (s && *s && n < sizeof(line) - 1) line[n++] = *s++;
    } else if (c == 'u') {
      unsigned int v = va_arg(args, unsigned int);
      char digits[10];
      uint8_t k = 0;
      do { digits[k++] = '0' + v % 10; v /= 10; } while (v && k < sizeof(digits));
      while (k && n < sizeof(line) - 1) line[n++] = digits[--k];
    } else if (c == '%') {
      line[n++] = '%';
    } else if (!c) {
      break;
    }
  }
#undef IOS_FMT_CHAR
  line[n] = 0;
  logCallback(line);
}

void IOSignal::logLine(const char *format, ...)
{
  if (!logFormatter) return;
  va_list args;
  va_start(args, format);
  logFormatter(logCallback, format, args);
  va_end(args);
}

void IOSignal::begin(Client *client, const char *_host, uint16_t _port )
{
  this->client = client;
  cong.init(client);
  if (!_rx_buffer) setRxBuffer(DEFAULT_RX_BUF_SIZE);
  this->_host = _host;
  this->_port = _port;
  if (state == IO_STOP) state = IO_CLOSED; // explicit restart after AUTH_CLEAR
}


void IOSignal::setRxBuffer(size_t size)
{
  if (!size) return;
  uint8_t *replacement = (uint8_t *)dynamic_alloc(size);
  if (!replacement) return;
  free(_rx_buffer);
  _rx_buffer = replacement;
  cong.clear();
  cong.setBufferSize(_rx_buffer, size);
}


// CID_REQ carries the RX buffer size (uint32 little endian), so the server does not send larger
// messages. Servers without this feature ignore the extra bytes.
// With setCaps() the capabilities asked follow (uint32 little endian, 9 bytes in all); the server
// answers with SERVER_CAPS before CID_RES. An older server ignores them and caps stays 0.
void IOSignal::sendCidReq()
{
  uint32_t size = cong._bufferSize;
  _buffer[0] = MsgType::CID_REQ;
  for (uint8_t i = 0; i < 4; i++) _buffer[1 + i] = (uint8_t)(size >> (8 * i));
  caps = 0;
  if (!wantCaps) { send(_buffer, 5); return; }
  _buffer[5] = wantCaps; // every capability this library knows is in the low byte
  _buffer[6] = _buffer[7] = _buffer[8] = 0;
  send(_buffer, 9);
}

void IOSignal::setCaps(uint32_t caps)
{
  wantCaps = (uint8_t)(caps & (CAP_SIGNAL_RESULT | CAP_SENDER | CAP_RX_SKIP_NOTICE | CAP_RESUME));
  capsHandler = wantCaps ? handleCapsMessage : nullptr;
  if ((wantCaps & CAP_RESUME) && !_resume) {
    _resume = (uint8_t *)calloc(30, 1);
    if (!_resume) wantCaps &= (uint8_t)~CAP_RESUME;
  }
  resumeHandler = (wantCaps & CAP_RESUME) ? handleResume : nullptr;
  if (_resume && !(wantCaps & CAP_RESUME)) _resume[0] = 0;
}

// Taking the anonymous CID back after a reconnect: a login with the ID '?' + id + 0 and the key the
// server gave (CID_KEY). The sketch sees no login state. A refusal (the server restarted, another
// address, too late) is not an error: the key is dropped and a new CID asked on the same connection.
bool IOSignal::handleResume(IOSignal *io, uint8_t step, uint8_t *message, uint32_t len)
{
  uint8_t *r = io->_resume;
  if (step == RESUME_HELLO)
  {
    r[0] &= RESUME_HAS_KEY;
    if (!(r[0] & RESUME_HAS_KEY) || io->useAuth) return false;
    uint8_t id8[8];
    id8[0] = '?';
    memcpy(id8 + 1, r + 1, 6);
    id8[7] = 0;
    io->copy_id8(id8);
    io->set_key((const char *)(r + 7));
    uint8_t authPack[MetaSize_AUTH_REQ];
    size_t size = io->auth_req(authPack, message, len);
    if (!size) return false;
    io->send(authPack, size);
    r[0] |= RESUME_SENT;
    return true;
  }
  if (!(r[0] & RESUME_SENT)) return false;
  r[0] &= (uint8_t)~RESUME_SENT;
  if (step == RESUME_AUTH_RES && io->verify_auth_res(message, len))
  {
    r[0] |= RESUME_OK;
    io->sendCidReq();
    return true;
  }
  // Refused, or not the server that gave the key: forget it.
  memset(r, 0, 30);
  io->clearAuth();
  if (step == RESUME_AUTH_RES) { io->client->stop(); io->clear(); io->state = IO_CLOSED; return true; }
  io->sendCidReq();
  return true;
}

static uint32_t readU32(const uint8_t *p)
{
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// message is the (decrypted) message in the receive buffer; it may be changed in place.
void IOSignal::handleCapsMessage(IOSignal *io, uint8_t *message, uint32_t len)
{
  switch (message[0])
  {
  case MsgType::SERVER_CAPS: // [type][caps u32]
    if (len >= 5) io->caps = message[1] & io->wantCaps;
    break;

  case MsgType::CID_KEY: // [type][id 6][key 22]
    if (len != 29 || !io->_resume || io->useAuth) break;
    memcpy(io->_resume + 1, message + 1, 28);
    io->_resume[29] = 0;
    io->_resume[0] |= RESUME_HAS_KEY;
    break;

  case MsgType::RX_SKIPPED: // [type][size u32]
    if (len < 5) break;
    io->rxSkippedSize = readU32(message + 1);
#if !defined(__AVR__)
    io->logLine(IOS_TEXT("[IOSignal] the server skipped a message of %u bytes: larger than the RX buffer."), (unsigned)io->rxSkippedSize);
#endif
    if (io->errorCallback) io->errorCallback(IO_ERR_RX_SKIPPED);
    break;

  case MsgType::SIGNAL_RES: // [type][mid u16][code u8][count u16]
    if (len >= 6 && io->resultCallback)
      io->resultCallback((uint16_t)(message[1] | (uint16_t)message[2] << 8), message[3],
                         (uint16_t)(message[4] | (uint16_t)message[5] << 8));
    break;

  case MsgType::SIGNAL_FROM: // [type][fromLen][from][tagLen][tag][payloadType][payload]
  {
    if (len < 4 || (uint32_t)message[1] > len - 4) break;
    const uint8_t fromLen = message[1];
    const uint8_t tagLen = message[2 + fromLen];
    if ((uint32_t)tagLen > len - 4 - fromLen) break;
    const uint8_t payloadType = message[3 + fromLen + tagLen];
    // The strings are ended in place, on the length and type bytes read above: no copy.
    message[2 + fromLen] = 0;
    message[3 + fromLen + tagLen] = 0;
    if (io->messageCallback)
    {
      io->from = (const char *)message + 2;
      io->messageCallback((char *)message + 3 + fromLen, payloadType, message + 4 + fromLen + tagLen,
                          len - 4 - fromLen - tagLen);
      io->from = "";
    }
    break;
  }
  }
}


void IOSignal::write(const uint8_t *buffer, uint32_t size)
{
  this->client->write(buffer, size);
}

bool IOSignal::send(const uint8_t *buffer, uint32_t size)
{
  if (!buffer || !size) return false;
  if (!cong.send(buffer, size)) {
    // A write that did not go out means the connection is stalled (e.g. the socket waited
    // its full timeout) or gone. Drop it so loop() reconnects, instead of blocking on
    // every later write while still looking connected.
    logLine(IOS_TEXT("[IOSignal] send failed: reconnecting."));
    if (client) client->stop();
    state = IO_CLOSED;
    return false;
  }
  if (buffer[0] != MsgType::PING && buffer[0] != MsgType::PONG) sentSinceAck = true;
  return true;
}

bool IOSignal::send_enc_mode(const uint8_t *buf, uint32_t bufSize)
{
  if (!buf || !bufSize || bufSize > (uint32_t)((size_t)-1) - MetaSize_ENC) return false;
  // useEncryption
  if (encMode == ENC_MODE::YES ||
      encMode == ENC_MODE::AUTO && isAuthorized)
  {
    if (!isAuthorized) return false;
    uint8_t *enc_buf = (uint8_t *)dynamic_alloc(bufSize + MetaSize_ENC);
    if (enc_buf == NULL)
      return false;

    uint32_t packSize = encrypt_session(enc_buf, buf, bufSize);
    const bool sent = packSize && send(enc_buf, packSize);
    free(enc_buf);
    return sent;
    // ('<<  [ENC]')
  }
  else
  {
    // ('<<  [PLAIN]' )
    return send(buf, bufSize);
  }
}

void IOSignal::ping()
{
  _buffer[0] = MsgType::PING;
  send(_buffer, 1);
}

void IOSignal::pong()
{
  _buffer[0] = MsgType::PONG;
  send(_buffer, 1);
}


void IOSignal::login(const char *auth_id, const char *auth_key)
{
  if (state != IO_SERVER_READY && state != IO_READY) return;
  if (resumed)
  {
    // A resumed connection has used its login: log in on a new one (the next loop() connects).
    auth(auth_id, auth_key);
    if (_resume) memset(_resume, 0, 30);
    close(MsgType::CLOSE);
    client->stop();
    return;
  }
  // instance manual login.
  set_id8(auth_id);
  set_key(auth_key);
  size_t size = auth_req(_buffer);
  if (size) send(_buffer, size);
}

void IOSignal::auth(const char *auth_id, const char *auth_key)
{
  // automatic
  // send auth_req when sever ready, re_auth when reconnect
  set_id8(auth_id);
  set_key(auth_key);
  useAuth = true;
}

void IOSignal::auth(const char *id_key)
{
  set_id_key( id_key );
  useAuth = true;
}


void IOSignal::subscribe(const char *tag)
{
  sendTagPacket(MsgType::SUBSCRIBE, tag);
}

void IOSignal::unsubscribe(const char *tag)
{
  sendTagPacket(MsgType::UNSUBSCRIBE, tag);
}

// [msgType][tagLen][tag]: the SUBSCRIBE and UNSUBSCRIBE packet.
void IOSignal::sendTagPacket(uint8_t msgType, const char *tag)
{
  if ( state != IO_READY ) return;
  int tagLen = strlen(tag);
  if (tagLen > 255)
    return;

  uint8_t *buf = NULL;
  bool useDefaultBuffer = (2 + tagLen) <= DEFAULT_TX_BUF_SIZE;
  if (useDefaultBuffer)
  {
    buf = _buffer;
  }
  else
  {
    buf = (uint8_t *)dynamic_alloc(2 + tagLen);
    if (buf == NULL)
      return;
  }
  buf[0] = msgType;
  buf[1] = tagLen;
  memcpy(buf + 2, tag, tagLen); // Tag length is explicit; no NUL on the wire.
  send_enc_mode(buf, 2 + tagLen);

  if (!useDefaultBuffer)
    free(buf);
}

bool IOSignal::signal2(const char *target, const char *topic, const char *data)
{
  const size_t targetLen = strlen(target);
  if (targetLen > 255) return false;
  const size_t topicLen = strlen(topic);
  if (topicLen > 255 - targetLen) return false;
  char tag[targetLen + topicLen + 1];
  memcpy(tag, target, targetLen);
  memcpy(tag + targetLen, topic, topicLen);
  tag[targetLen + topicLen] = 0;
  return signal(tag, data);
}

bool IOSignal::signal2(const char *target, const char *topic, const char *data1, const char *data2)
{
  const size_t targetLen = strlen(target);
  if (targetLen > 255) return false;
  const size_t topicLen = strlen(topic);
  if (topicLen > 255 - targetLen) return false;
  char tag[targetLen + topicLen + 1];
  memcpy(tag, target, targetLen);
  memcpy(tag + targetLen, topic, topicLen);
  tag[targetLen + topicLen] = 0;
  return signal(tag, data1, data2);
}

// signal : no payload
bool IOSignal::signal(const char *tag)
{
  if ( state != IO_READY ) return false;
  int tagLen = strlen(tag);
  if (tagLen > 255)
    return false;

  uint8_t *buf = NULL;

  bool useDefaultBuffer = (3 + tagLen) <= DEFAULT_TX_BUF_SIZE;
  if (useDefaultBuffer)
  {
    buf = _buffer;
  }
  else
  {
    buf = (uint8_t *)dynamic_alloc(3 + tagLen);
    if (buf == NULL)
      return false;
  }

  buf[0] = MsgType::SIGNAL;
  buf[1] = tagLen;
  memcpy(buf + 2, tag, tagLen); // The following byte stores the payload type.
  buf[2 + tagLen] = PAYLOAD_TYPE::EMPTY;
  const bool sent = send_enc_mode(buf, 3 + tagLen);

  if (!useDefaultBuffer)
    free(buf);
  return sent;
}

// siganl : string payload.
bool IOSignal::signal(const char *tag, const char *data)
{
  if ( state != IO_READY ) return false;
  int tagLen = strlen(tag);
  if (tagLen > 255)
    return false;

  uint32_t dataLen = strlen(data) + 1; // put null charactor
  uint8_t *buf = NULL;

  bool useDefaultBuffer = (3 + tagLen + dataLen) <= DEFAULT_TX_BUF_SIZE;
  if (useDefaultBuffer)
  {
    buf = _buffer;
  }
  else
  {
    buf = (uint8_t *)dynamic_alloc(3 + tagLen + dataLen);
    if (buf == NULL)
      return false;
  }

  buf[0] = MsgType::SIGNAL;
  buf[1] = tagLen;
  strcpy((char *)buf + 2, tag);
  buf[2 + tagLen] = PAYLOAD_TYPE::TEXT;
  memcpy(buf + 3 + tagLen, data, dataLen);
  const bool sent = send_enc_mode(buf, 3 + tagLen + dataLen);

  if (!useDefaultBuffer)
    free(buf);
  return sent;
}

// MJSON inputs must not contain double quotes, backslashes or control bytes.
// UTF-8 bytes are copied unchanged; no JSON escaping is performed.
bool IOSignal::signal(const char *tag, const char *data1, const char *data2)
{
  if (state != IO_READY) return false;
  const size_t tagLen = strlen(tag);
  if (tagLen > 255) return false;

  const size_t data1Len = strlen(data1);
  const size_t data2Len = strlen(data2);

  // Seven JSON punctuation bytes plus the signal header and tag.
  // Check size_t arithmetic before allocation, including on 16-bit boards.
  const size_t fixedLen = 3 + tagLen + 7;
  if (data1Len > (size_t)-1 - fixedLen ||
      data2Len > (size_t)-1 - fixedLen - data1Len) return false;
  const size_t packetLen = fixedLen + data1Len + data2Len;
  const bool useDefaultBuffer = packetLen <= DEFAULT_TX_BUF_SIZE;
  uint8_t *buf = useDefaultBuffer ? _buffer : (uint8_t *)dynamic_alloc(packetLen);
  if (buf == NULL) return false;

  buf[0] = MsgType::SIGNAL;
  buf[1] = tagLen;
  memcpy(buf + 2, tag, tagLen);
  buf[2 + tagLen] = PAYLOAD_TYPE::MJSON;

  uint8_t *dest = buf + 3 + tagLen;
  *dest++ = '['; *dest++ = '"';
  memcpy(dest, data1, data1Len);
  dest += data1Len;
  *dest++ = '"'; *dest++ = ','; *dest++ = '"';
  memcpy(dest, data2, data2Len);
  dest += data2Len;
  *dest++ = '"'; *dest = ']';

  const bool sent = send_enc_mode(buf, packetLen);
  if (!useDefaultBuffer) free(buf);
  return sent;
}

// siganl : binary payload.
bool IOSignal::signal(const char *tag, const uint8_t *data, uint32_t dataLen)
{
  if ( state != IO_READY ) return false;
  int tagLen = strlen(tag); // no count null char
  if (tagLen > 255)
    return false;
  uint8_t *buf = NULL;

  bool useDefaultBuffer = (3 + tagLen + dataLen) <= DEFAULT_TX_BUF_SIZE;
  if (useDefaultBuffer)
  {
    buf = _buffer;
  }
  else
  {
    buf = (uint8_t *)dynamic_alloc(3 + tagLen + dataLen);
    if (buf == NULL)
      return false;
  }

  buf[0] = MsgType::SIGNAL;
  buf[1] = tagLen; //  ch str len
  strcpy((char *)buf + 2, tag);
  buf[2 + tagLen] = PAYLOAD_TYPE::BINARY;
 

  memcpy(buf + 3 + tagLen, data, dataLen);
  const bool sent = send_enc_mode(buf, (3 + tagLen + dataLen));

  if (!useDefaultBuffer)
    free(buf);
  return sent;
}

bool IOSignal::signal2(const char *target, const char *topic, const uint8_t *data, uint32_t dataLen)
{
  if ( state != IO_READY ) return false;
  const size_t targetLen = strlen(target);
  if (targetLen > 255) return false;
  const size_t topicLen = strlen(topic);
  if (topicLen > 255 - targetLen) return false;
  char tag[targetLen + topicLen + 1];
  memcpy(tag, target, targetLen);
  memcpy(tag + targetLen, topic, topicLen);
  tag[targetLen + topicLen] = 0;
  return signal(tag, data, dataLen);
}

bool IOSignal::signal_e2e(const char *tag, const uint8_t *data, uint32_t dataLen, const char *dataKey)
{
  if (state != IO_READY || !tag || !dataKey || !*dataKey || (!data && dataLen)) return false;
  const size_t tagLen = strlen(tag);
  if (tagLen > 255) return false;
  const bool encryptLink = encMode == ENC_MODE::YES || (encMode == ENC_MODE::AUTO && isAuthorized);
  if (encryptLink && !isAuthorized) return false;
  const size_t headerLen = 3 + tagLen;
  const size_t dataOffset = headerLen + (encryptLink ? MetaSize_ENC : 0);
  if (dataLen > (uint32_t)((size_t)-1) - dataOffset - MetaSize_ENC_PACK) return false;
  uint8_t *buf = (uint8_t *)dynamic_alloc(dataOffset + MetaSize_ENC_PACK + dataLen);
  if (!buf) return false;
  uint8_t *header = buf;
  header[0] = MsgType::SIGNAL_E2E;
  header[1] = tagLen;
  memcpy(header + 2, tag, tagLen);
  header[2 + tagLen] = PAYLOAD_TYPE::BINARY;
  if (encryptLink) {
    if (encrypt_session(buf, header, headerLen, Boho::MsgType::ENC_E2E) != dataOffset) { free(buf); return false; }
  }
  const uint32_t size = encrypt_e2e(buf + dataOffset, data, dataLen, dataKey);
  const bool sent = size && send(buf, dataOffset + size);
  free(buf);
  return sent;
}


// [SIGNAL_REQ][mid u16] + a SIGNAL without its type byte. The server answers with SIGNAL_RES.
uint16_t IOSignal::deliverPacket(const char *tag, uint8_t payloadType, const uint8_t *data, uint32_t dataLen)
{
  if (state != IO_READY || !(caps & CAP_SIGNAL_RESULT) || !tag || (!data && dataLen)) return 0;
  const size_t tagLen = strlen(tag);
  if (tagLen > 255) return 0;
  const size_t headerLen = 5 + tagLen;
  if (dataLen > (uint32_t)((size_t)-1) - headerLen) return 0;
  const size_t packetLen = headerLen + dataLen;
  const bool useDefaultBuffer = packetLen <= DEFAULT_TX_BUF_SIZE;
  uint8_t *buf = useDefaultBuffer ? _buffer : (uint8_t *)dynamic_alloc(packetLen);
  if (buf == NULL) return 0;

  if (!++lastMid) lastMid = 1; // 0 means "not sent"
  const uint16_t mid = lastMid;
  buf[0] = MsgType::SIGNAL_REQ;
  buf[1] = (uint8_t)mid;
  buf[2] = (uint8_t)(mid >> 8);
  buf[3] = tagLen;
  memcpy(buf + 4, tag, tagLen);
  buf[4 + tagLen] = payloadType;
  if (dataLen) memcpy(buf + headerLen, data, dataLen);
  const bool sent = send_enc_mode(buf, packetLen);
  if (!useDefaultBuffer) free(buf);
  return sent ? mid : 0;
}

uint16_t IOSignal::deliver(const char *tag)
{
  return deliverPacket(tag, PAYLOAD_TYPE::EMPTY, nullptr, 0);
}

// Text payload, with its NUL like signal(tag, text).
uint16_t IOSignal::deliver(const char *tag, const char *data)
{
  if (!data) return 0;
  return deliverPacket(tag, PAYLOAD_TYPE::TEXT, (const uint8_t *)data, strlen(data) + 1);
}

uint16_t IOSignal::deliver(const char *tag, const uint8_t *data, uint32_t dataLen)
{
  return deliverPacket(tag, PAYLOAD_TYPE::BINARY, data, dataLen);
}


void IOSignal::onMessage(void (*messageCallback)(char *, uint8_t, uint8_t *, size_t))
{
  this->messageCallback = messageCallback;
}

void IOSignal::onResult(void (*resultCallback)(uint16_t, uint8_t, uint16_t))
{
  this->resultCallback = resultCallback;
}

void IOSignal::onReady(void (*readyCallback)(void))
{
  this->readyCallback = readyCallback;
}

void IOSignal::onError(void (*errorCallback)(uint8_t))
{
  this->errorCallback = errorCallback;
}

void IOSignal::setLog(void (*logCallback)(const char *))
{
  this->logCallback = logCallback;
  logFormatter = logCallback ? formatLog : nullptr;
}



void IOSignal::close(uint8_t reason)
{
  _buffer[0] = MsgType::CLOSE;
  _buffer[1] = reason;
  send(_buffer, 2);
  this->client->flush();
  clear();
  state = IO_CLOSED;
}

void IOSignal::clear(void)
{
  cong.drop();
  cong.clear();
  isAuthorized = false;
  caps = 0;
  resumed = false;
}


IOSignal::~IOSignal()
{
  if (_rx_buffer != nullptr) {
    free(_rx_buffer);
  }
  if (_resume != nullptr) free(_resume);
}