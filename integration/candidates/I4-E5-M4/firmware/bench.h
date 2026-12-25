#pragma once
#include <stdint.h>
#include <stddef.h>
// A-classic, A-FD, B-classic, B-FD, DoIP payload, KWP
int e2_permit(unsigned mode,unsigned loom,unsigned mv,unsigned usb_mv,unsigned id_mv,unsigned checked);
int e2_rx(unsigned mode,const uint8_t *frame,size_t n,uint8_t *payload,size_t room,int response);
int e2_tx(unsigned mode,const uint8_t *payload,size_t n,uint8_t *frame,size_t room,int response);
int e2_test(void);
