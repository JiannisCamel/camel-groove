/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the real USB-MIDI OUT queue and EP1 transmitter,
 * including the 0.2.48 MIDI bound: up to 4 MIDI packets lead a bulk
 * packet between SysEx messages (a mirror chunk is exactly two full
 * bulks, so SysEx-first starved clock behind the queued stream),
 * and MIDI never splits a SysEx message in progress. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define RING_PUBLISH() __asm__ volatile("" ::: "memory")

static uint32_t fake_reg, fake_csr;
static uint8_t sent[64];
static uint32_t sent_n, sent_count;
static int fails;

uint32_t fm1_usb_sie_on(void);
void fm1_usb_sie_wr_start(uint32_t r, uint32_t v);
void fm1_usb_sie_rd_start(uint32_t r);
uint32_t fm1_usb_sie_done(void);
uint32_t fm1_usb_sie_data(void);
void fm1_usb_ep_send(uint32_t ep, void *p, uint32_t n);
/* The hardware HAL is deliberately absent in this host test.  Declare the
 * complete low-level surface used by usb.c and provide inert stubs below. */
void fm1_usb_ep_txbuf(uint32_t ep, void *p);
void fm1_usb_ep_rxbuf(uint32_t ep, void *p);
void fm1_usb_ep_enable(uint32_t eps);
void fm1_usb_ep4_txbuf(void *p);
void fm1_usb_ep0_send(void *p, uint32_t n);
void fm1_usb_rx_sync(void);
void fm1_usb_ep4_send(void *p, uint32_t n);
uint32_t fm1_usb_sof_take(void);
void fm1_usb_ep0_buf(void *p);
void fm1_usb_reset(void);
void fm1_usb_attach(void *ep0);
void fm1_usb_off(void);

void fm1_delay_ms(uint32_t ms) { (void)ms; }

#define X0X_USB_HOST_TEST 1
#define FELUCCA_OTA 1
#define FELUCCA_CDC 0
#define FELUCCA_UAC 1
#include "usb.c"

uint32_t fm1_usb_sie_on(void) { return 1; }
void fm1_usb_sie_wr_start(uint32_t r, uint32_t v)
{
    fake_reg = r;
    if (r == 17u) fake_csr = v;
}
void fm1_usb_sie_rd_start(uint32_t r) { fake_reg = r; }
uint32_t fm1_usb_sie_done(void) { return 1; }
uint32_t fm1_usb_sie_data(void)
{
    return fake_reg == 17u ? fake_csr : 0;
}
void fm1_usb_ep_send(uint32_t ep, void *p, uint32_t n)
{
    if (ep != 1u || n > sizeof sent) {
        fails++;
        return;
    }
    memcpy(sent, p, n);
    sent_n = n;
    sent_count++;
}

/* These hardware paths are not exercised by this queue/transmitter test. */
void fm1_usb_ep_txbuf(uint32_t ep, void *p) { (void)ep; (void)p; }
void fm1_usb_ep_rxbuf(uint32_t ep, void *p) { (void)ep; (void)p; }
void fm1_usb_ep_enable(uint32_t eps) { (void)eps; }
void fm1_usb_ep4_txbuf(void *p) { (void)p; }
void fm1_usb_ep0_send(void *p, uint32_t n) { (void)p; (void)n; }
void fm1_usb_rx_sync(void) {}
void fm1_usb_ep4_send(void *p, uint32_t n) { (void)p; (void)n; }
uint32_t fm1_usb_sof_take(void) { return 0; }
void fm1_usb_ep0_buf(void *p) { (void)p; }
void fm1_usb_reset(void) {}
void fm1_usb_attach(void *ep0) { (void)ep0; }
void fm1_usb_off(void) {}

static void reset_test(void)
{
    usb.config = 1;
    usb.tx_pkts = 0;
    mo_r = mo_w = 0;
    so_r = so_w = 0;
    sx_busy = 0;
    sx_mid = 0;
    fake_reg = fake_csr = 0;
    sent_n = sent_count = 0;
    memset(sent, 0, sizeof sent);
}

static void check(int ok, const char *name)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok) fails++;
}

int main(void)
{
    uint32_t i;
    int ok;

    reset_test();
    for (i = 0; i < 17; i++)
        midi_out_event(0xD0000000u | i);

    ep1_tx();
    ok = sent_count == 1 && sent_n == 64 && mo_r == 16;
    for (i = 0; ok && i < 16; i++)
        ok = sent[i * 4] == i &&
             sent[i * 4 + 1] == 0 &&
             sent[i * 4 + 2] == 0 &&
             sent[i * 4 + 3] == 0xD0;
    check(ok, "64-byte packet contains exactly 16 MIDI events");

    ep1_tx();
    check(sent_count == 1 && mo_r == 16,
          "pending endpoint blocks the next packet");

    fake_csr = 0;
    ep1_tx();
    check(sent_count == 2 && sent_n == 4 && mo_r == 17 &&
          sent[0] == 16 && sent[3] == 0xD0,
          "remaining event is sent after endpoint completion");

    /* 0.2.48: between SysEx messages, MIDI leads the bulk (up to 4
     * packets), then SysEx follows in the same transfer */
    reset_test();
    sx_out_q[0] = 0xAABBCCDDu;
    so_w = 1;
    midi_out_event(0x11223344u);
    ep1_tx();
    ok = sent_count == 1 && sent_n == 8 &&
         sent[0] == 0x44 && sent[1] == 0x33 &&
         sent[2] == 0x22 && sent[3] == 0x11 &&
         sent[4] == 0xDD && sent[5] == 0xCC &&
         sent[6] == 0xBB && sent[7] == 0xAA &&
         so_r == 1 && mo_r == 1;
    check(ok, "MIDI leads the bulk between SysEx messages (0.2.48)");

    /* a full mirror chunk queued (32 SysEx packets: 31x CIN 4 + CIN 7
     * end) with clock waiting: first bulk = 4 MIDI + 12 SysEx, second
     * bulk is mid-SysEx so no MIDI splits it, and the next chunk's
     * bulk leads with MIDI again -- clock waits behind at most the
     * bulk in flight, not the whole queued stream */
    reset_test();
    for (i = 0; i < 64; i++)
        sx_out_q[i] = 0x11223304u;            /* CIN 4: SysEx continues */
    sx_out_q[31] = 0x11223307u;               /* CIN 7: chunk 1 ends */
    sx_out_q[63] = 0x11223307u;               /* chunk 2 ends */
    so_w = 64;
    for (i = 0; i < 6; i++)
        midi_out_event(0x0000F80Fu);          /* clock packets waiting */
    ep1_tx();
    ok = sent_count == 1 && sent_n == 64 && mo_r == 4 && so_r == 12 &&
         sent[0] == 0x0F && sent[1] == 0xF8 &&          /* clock first */
         sent[16] == 4;                                  /* then SysEx */
    check(ok, "clock leads the bulk ahead of a queued mirror chunk");
    fake_csr = 0;
    ep1_tx();                                 /* mid-SysEx bulk: no MIDI inside */
    ok = sent_count == 2 && sent_n == 64 && mo_r == 4 && so_r == 28 &&
         sent[0] == 4;
    check(ok, "MIDI does not split a SysEx message in progress");
    fake_csr = 0;
    ep1_tx();                                 /* chunk 1 ends in this bulk */
    ok = sent_count == 3 && sent_n == 24 && mo_r == 6 && so_r == 32 &&
         sent[0] == 4 && sent[12] == 7 &&                /* ...CIN 7 end, */
         sent[16] == 0x0F;                               /* then the waiting clock */
    check(ok, "waiting clock follows the chunk end in the same bulk");

    /* an aborted SysEx (producer timed out mid-message: a CIN 4 packet
     * and nothing after it) is terminated on the wire and MIDI flows
     * in the same transfer, instead of sx_mid blocking it forever */
    reset_test();
    sx_out_q[0] = 0x1122F004u;          /* CIN 4: F0 22 11, message continues... */
    so_w = 1;
    midi_out_event(0x403C9009u);        /* a note waiting behind it */
    ep1_tx();
    ok = sent_count == 1 && sent_n == 12 &&
         sent[0] == 9 && sent[1] == 0x90 &&           /* MIDI leads (0.2.48), */
         sent[4] == 4 && sent[5] == 0xF0 &&           /* then the aborted SysEx, */
         sent[8] == 5 && sent[9] == 0xF7 &&           /* then its terminator */
         !sx_mid && mo_r == 1;
    check(ok, "aborted SysEx terminated, MIDI not blocked");

    printf(fails ? "usb-midi-out: %d FAILED\n" : "usb-midi-out: ok\n", fails);
    return fails != 0;
}
