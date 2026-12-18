#ifndef INC_DTMF_DTMF_TYPES_H_
#define INC_DTMF_DTMF_TYPES_H_

#include <stdint.h>

#define DTMF_BUFFER_RX_SIZE  			1200
#define DTMF_HALF_BUFFER_RX_SIZE  		(DTMF_BUFFER_RX_SIZE >> 1)
#define DTMF_COUNT_NUM  			8
#define DTMF_HALF_COUNT_NUM  			(DTMF_COUNT_NUM >> 1)

typedef enum
{
  DTMF_IDLE,
  DTMF_START,
  DTMF_CHECK,
  DTMF_STOP,
  DTMF_HANGUP,
  DTMF_TIMEOUT,
  DTMF_SIREN_FINISHED
} DTMFEvent_t;

typedef enum
{
  DTMF_LINE_NONE,
  DTMF_LINE_LOCAL,
  DTMF_LINE_RING
} DTMFLine_t;

typedef struct
{
  DTMFEvent_t event;
  DTMFLine_t line;
  int16_t *data;
  volatile uint8_t *in_use;
} DTMFMessage_t;

#endif /* INC_DTMF_DTMF_TYPES_H_ */
