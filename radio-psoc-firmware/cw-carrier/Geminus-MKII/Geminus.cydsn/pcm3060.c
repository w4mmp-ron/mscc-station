// Copyright 2013 David Turnbull AE9RB
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
// 09/30/2014 Additions to support low latency CW and Iambic funtionality  Ron Patton / W4MMP
// 01/01/2015 Added Semi Break-in Support Ron Patton / W4MMP
// 10/20/2016 Added Support for Omnia SDR Proficio
// Copyright © 2015-2016 Omnia SDR

// Variable naming conventions:     E_<variable> -> Externally defined global
//                                  ff_<variable> -> Externally defined global stored in flash memory
//                                  ee_<variable> -> Externally defined global to be stored in EEPROM memory
//                                  l_<variable> -> locally defined variable
//                                  All UPPERCASE -> Define
#include "cytypes.h"
#include <basic-plus.h>

#define PCM3060_I2C_ADDR 0x46
#define USB_AUDIO_BUFS 3
//extern struct band_volume E_band_and_volume[10];

volatile uint8 RxI2S[USB_AUDIO_BUFS][I2S_BUF_SIZE], RxI2S_Stage;
volatile uint8 TxI2S[USB_AUDIO_BUFS][I2S_BUF_SIZE], TxI2S_Stage, TxI2S_Zero = 0;

uint8 RxI2S_Stage_TD[3], RxI2S_Buff_TD[USB_AUDIO_BUFS];

/* Stored CW carrier (2.157, as Black Pill 3.25). The host (ms-sdr with CW_CARRIER=1) sends one
 * 1 ms block of transmit I/Q (96 frames, 384 bytes, same bytes as USB audio) in 6 pieces. In CW
 * with a block stored, the transmit DMA reads that block over and over instead of the USB
 * buffers, so the host need not stream transmit audio in CW. Two copies: a new block is written
 * into the copy not playing. The block goes active when the host reads the status after the
 * last piece (the host always does; by then the data stage has finished), like CMD_KEYER_BOOT. */
#define CAR_NONE 0xFFu
volatile uint8 CwCar[2][I2S_BUF_SIZE];
static volatile uint8 car_active = CAR_NONE;   // copy the DMA plays, or CAR_NONE
static uint8 car_fill = 0;                      // copy being written
static uint8 car_got = 0;                       // pieces received, one bit each
static uint8 car_pending = 0;                   // last piece in: activate at the status read
static volatile uint8 car_ready = 0;            // status read seen: main loop swaps + activates
static uint8 car_applied = CAR_NONE;           // what the DMA TDs point at now (main loop)
#define CAR_SWAP_CHUNK 32u                      // 1.248: bytes swapped per main loop pass (multiple of 4)
static uint16 car_pos = 0;                      // 1.248: swap progress in the ready block (main loop)
static volatile uint8 car_restart = 0;          // 1.248: ISR (clear / new block): start the swap from 0

void DmaRxInit() {
    uint8 i;
    RxI2S_Stage_DmaInitialize(1, 1, HI16(CYDEV_PERIPH_BASE), HI16(CYDEV_SRAM_BASE));
    RxI2S_Buff_DmaInitialize(1, 1, HI16(CYDEV_SRAM_BASE), HI16(CYDEV_SRAM_BASE));
    for (i=0; i < 3; i++) RxI2S_Stage_TD[i]=CyDmaTdAllocate();
    for (i=0; i < USB_AUDIO_BUFS; i++) RxI2S_Buff_TD[i]=CyDmaTdAllocate();
}

void DmaRxStart(void) {
    uint8 i, n;

    for (i=0; i < 3; i++) {
        if (i==2) {
            CyDmaTdSetConfiguration(RxI2S_Stage_TD[i], 1, RxI2S_Stage_TD[0], 0 );
        } else {
            CyDmaTdSetConfiguration(RxI2S_Stage_TD[i], 1, RxI2S_Stage_TD[i+1], RxI2S_Stage__TD_TERMOUT_EN );
        }
        CyDmaTdSetAddress(RxI2S_Stage_TD[i], LO16((uint32)I2S_RX_FIFO_0_PTR), LO16((uint32)&RxI2S_Stage));
    }
    CyDmaClearPendingDrq(RxI2S_Stage_DmaHandle);
    CyDmaChSetInitialTd(RxI2S_Stage_DmaHandle, RxI2S_Stage_TD[0]);

    for (i=0; i < USB_AUDIO_BUFS; i++) {
        n = i + 1;
        if (n >= USB_AUDIO_BUFS) n=0;
        CyDmaTdSetConfiguration(RxI2S_Buff_TD[i], I2S_BUF_SIZE, RxI2S_Buff_TD[n], TD_INC_DST_ADR);
        CyDmaTdSetAddress(RxI2S_Buff_TD[i], LO16((uint32)&RxI2S_Stage), LO16((uint32)RxI2S[i]));
    }
    CyDmaClearPendingDrq(RxI2S_Buff_DmaHandle);
    CyDmaChSetInitialTd(RxI2S_Buff_DmaHandle, RxI2S_Buff_TD[0]);

    CyDmaChEnable(RxI2S_Buff_DmaHandle, 1u);
    CyDmaChEnable(RxI2S_Stage_DmaHandle, 1u);
}


uint8 TxI2S_Stage_TD[3], TxI2S_Buff_TD[USB_AUDIO_BUFS], TxI2S_Zero_TD[USB_AUDIO_BUFS];

void DmaTxInit() {
    uint8 i;
    TxI2S_Buff_DmaInitialize(1, 1, HI16(CYDEV_SRAM_BASE), HI16(CYDEV_SRAM_BASE));
    TxI2S_Stage_DmaInitialize(1, 1, HI16(CYDEV_SRAM_BASE), HI16(CYDEV_PERIPH_BASE));
    TxI2S_Zero_DmaInitialize(1, 1, HI16(CYDEV_SRAM_BASE), HI16(CYDEV_SRAM_BASE));
    for (i=0; i < 3; i++) TxI2S_Stage_TD[i]=CyDmaTdAllocate();
    for (i=0; i < USB_AUDIO_BUFS; i++) TxI2S_Buff_TD[i]=CyDmaTdAllocate();
    for (i=0; i < USB_AUDIO_BUFS; i++) TxI2S_Zero_TD[i]=CyDmaTdAllocate();
}

void DmaTxStart(void) {
    uint8 i, n;
    
    for (i=0; i < 3; i++) {
        if (i==2) {
            CyDmaTdSetConfiguration(TxI2S_Stage_TD[i], 1, TxI2S_Stage_TD[0], 0 );
            CyDmaTdSetAddress(TxI2S_Stage_TD[i], LO16((uint32)&TxI2S_Zero), LO16((uint32)I2S_TX_FIFO_0_PTR));
        } else {
            CyDmaTdSetConfiguration(TxI2S_Stage_TD[i], 1, TxI2S_Stage_TD[i+1], TxI2S_Stage__TD_TERMOUT_EN );
            CyDmaTdSetAddress(TxI2S_Stage_TD[i], LO16((uint32)&TxI2S_Stage), LO16((uint32)I2S_TX_FIFO_0_PTR));
        }
    }
    CyDmaClearPendingDrq(TxI2S_Stage_DmaHandle);
    CyDmaChSetInitialTd(TxI2S_Stage_DmaHandle, TxI2S_Stage_TD[0]);
    
    for (i=0; i < USB_AUDIO_BUFS; i++) {
        n = i + 1;
        if (n >= USB_AUDIO_BUFS) {
            n=0;
            CyDmaTdSetConfiguration(TxI2S_Buff_TD[i], I2S_BUF_SIZE, TxI2S_Buff_TD[n], TD_INC_SRC_ADR | TxI2S_Buff__TD_TERMOUT_EN);    
        } else {
            CyDmaTdSetConfiguration(TxI2S_Buff_TD[i], I2S_BUF_SIZE, TxI2S_Buff_TD[n], TD_INC_SRC_ADR);    
        }
        CyDmaTdSetAddress(TxI2S_Buff_TD[i], LO16((uint32)TxI2S[i]), LO16((uint32)&TxI2S_Stage));
        CyDmaTdSetConfiguration(TxI2S_Zero_TD[i], I2S_BUF_SIZE, TxI2S_Zero_TD[n], TD_INC_DST_ADR );
        CyDmaTdSetAddress(TxI2S_Zero_TD[i], LO16((uint32)&TxI2S_Zero), LO16((uint32)TxI2S[i]));
    }
    CyDmaClearPendingDrq(TxI2S_Buff_DmaHandle);
    CyDmaChSetInitialTd(TxI2S_Buff_DmaHandle, TxI2S_Buff_TD[0]);
    CyDmaClearPendingDrq(TxI2S_Zero_DmaHandle);
    CyDmaChSetInitialTd(TxI2S_Zero_DmaHandle, TxI2S_Zero_TD[0]);

    CyDmaChEnable(TxI2S_Zero_DmaHandle, 1u);
    CyDmaChSetRequest(TxI2S_Buff_DmaHandle, CPU_REQ);
    CyDmaChEnable(TxI2S_Buff_DmaHandle, 1u);
    CyDmaChEnable(TxI2S_Stage_DmaHandle, 1u);
}

uint8* PCM3060_TxBuf(void) {
    return TxI2S[SyncSOF_USB_Buffer()];
}

uint8* PCM3060_RxBuf(void) {
    return RxI2S[SyncSOF_USB_Buffer()];
}

void PCM3060_SetTxBufAddress(uint16 source) 
{
    uint8 buffer_idx = SyncSOF_USB_Buffer();
    // DMA register of the buffer source address.
    CY_SET_REG16((reg16*)&CY_DMA_TDMEM_STRUCT_PTR[TxI2S_Buff_TD[buffer_idx]].TD1[0u], source);
}

// Set the address of the TX buffer to be transmitted by the DMA to a default buffer address.
void PCM3060_SetTxBufAddressDefault()
{
    uint8 buffer_idx = SyncSOF_USB_Buffer();
    // DMA register of the buffer source address.
    CY_SET_REG16(
        (reg16*)&CY_DMA_TDMEM_STRUCT_PTR[TxI2S_Buff_TD[buffer_idx]].TD1[0u], 
        LO16((uint32)TxI2S[buffer_idx]));
}

/* USB (OUT setup): buffer for piece n of a new block, 0 = refused. */
uint8* PCM3060_CarPiece(uint8 n) {
    if (n >= CW_CARRIER_PIECES) return 0;
    if (car_ready) return 0;                        // main loop still swapping the last block
    if (TX_Request || E_PTT || E_key_down) return 0; // 1.247: no new sample while transmitting (key-down covers the hang); trans resends
    if (n == 0) {
        car_got = 0;
        car_pending = 0;
        car_restart = 1;
        car_fill = (car_active == 0) ? 1 : 0;
    } else if (car_fill == car_active) {
        return 0;                                   // no piece 0 first: never write the playing copy
    }
    car_got |= (uint8)(1u << n);
    if (n == CW_CARRIER_PIECES - 1 && car_got == (uint8)((1u << CW_CARRIER_PIECES) - 1u)) {
        car_pending = 1;
    }
    return (uint8*)&CwCar[car_fill][(uint16)n * CW_CARRIER_PIECE];
}

void PCM3060_CarClear(void) {
    car_active = CAR_NONE;
    car_got = 0;
    car_pending = 0;
    car_ready = 0;
    car_restart = 1;
}

/* USB (IN): status byte. A finished block is only flagged here (the data stage is over by now);
 * the main loop swaps it and makes it active (ISRs only set variables). Bit 1 counts a flagged
 * block as active: ms-sdr reads it right after the last piece. */
uint8 PCM3060_CarStatus(void) {
    if (car_pending) {
        car_pending = 0;
        car_got = 0;
        car_ready = 1;
    }
    return (uint8)(0x01u | ((car_active != CAR_NONE || car_ready) ? 0x02u : 0x00u));
}

/* Main loop: put a flagged block in the order the USB DMA would have stored it
 * (Audio_USB_ReadOutEP: 2- or 4-byte swap, Audio_IQ_Channels), then make it active. Pieces are
 * refused while car_ready is set, so nothing writes the block during the swap.
 * 1.248: CAR_SWAP_CHUNK bytes per pass (state machine), not all 384 at once: the whole swap held
 * the main loop ~1.5 ms, Audio_Main / Sync_Main missed USB frames -> short spike in receive at
 * every new block (every CW power slider move). */
static void car_swap(void) {
    uint16 i, end;
    uint8 a, b, s;
    volatile uint8 *p;
    s = CyEnterCriticalSection();
    if (car_restart) {                               // cleared or a new block since the last pass
        car_restart = 0;
        car_pos = 0;
    }
    CyExitCriticalSection(s);
    if (!car_ready) return;
    if (TX_Request || E_PTT || E_key_down) return;  // 1.247: waits for receive; the playing sample never changes mid-transmission
    if (car_pos < I2S_BUF_SIZE) {
        p = CwCar[car_fill];
        end = car_pos + CAR_SWAP_CHUNK;
        if (end > I2S_BUF_SIZE) end = I2S_BUF_SIZE;
        for (i = car_pos; i < end; i += 4) {
            if (Audio_IQ_Channels & 0x02) {          // 2-byte swap: a1 a0 b1 b0
                a = p[i]; p[i] = p[i + 1]; p[i + 1] = a;
                a = p[i + 2]; p[i + 2] = p[i + 3]; p[i + 3] = a;
            } else {                                 // 4-byte swap: b1 b0 a1 a0
                a = p[i]; b = p[i + 1];
                p[i] = p[i + 3]; p[i + 1] = p[i + 2];
                p[i + 2] = b; p[i + 3] = a;
            }
        }
        car_pos = end;
        return;                                      // next chunk on the next pass
    }
    s = CyEnterCriticalSection();                    // a clear (0xFF) during the swap wins
    if (car_ready && !car_restart) {                 // 1.248: not if a clear / new block came in meanwhile
        car_active = car_fill;
        car_ready = 0;
        car_pos = 0;
    }
    CyExitCriticalSection(s);
}

/* Main loop: point the three transmit buffer TDs at the stored block in CW, back at the USB
 * buffers otherwise (same TD field as PCM3060_SetTxBufAddress). */
void PCM3060_CarMain(void) {
    uint8 want;
    uint8 i;
    car_swap();
    want = (E_host_mode == 'C') ? car_active : CAR_NONE;
    if (want == car_applied) return;
    for (i = 0; i < USB_AUDIO_BUFS; i++) {
        CY_SET_REG16((reg16*)&CY_DMA_TDMEM_STRUCT_PTR[TxI2S_Buff_TD[i]].TD1[0u],
                     (want == CAR_NONE) ? LO16((uint32)TxI2S[i]) : LO16((uint32)CwCar[want]));
    }
    car_applied = want;
}

uint8 PCM3060_SetRegister(uint8 reg, uint8 val) {
    uint8 pcm3060_cmd[2], i, state = 0;
    uint16 err = 0;

    while (state < 2) {
        switch (state) {
        case 0:
            /* 2.162 (AF5Z, as Proficio Legacy 1.243): clear the sticky status first and start only when the
             * master takes the transfer. Was: a WR_CMPLT left by an earlier I2C transfer (display, keyer...)
             * read as done at once, even when this write never started (bus busy) -> mute/unmute lost. */
            pcm3060_cmd[0] = reg;
            pcm3060_cmd[1] = val;
            (void) I2C_DISPLAY_MasterClearStatus();
            if (I2C_DISPLAY_MasterWriteBuf(PCM3060_I2C_ADDR, pcm3060_cmd, 2, I2C_DISPLAY_MODE_COMPLETE_XFER)
                    == I2C_DISPLAY_MSTR_NO_ERROR)
                state++;
            break;
        case 1:
            i = I2C_DISPLAY_MasterStatus();
            if (i & I2C_DISPLAY_MSTAT_XFER_INP) {
                /* still sending */
            } else if (i & I2C_DISPLAY_MSTAT_ERR_XFER) {
                state--;
            } else if (i & I2C_DISPLAY_MSTAT_WR_CMPLT) {
                state++;
            }
            break;
        }
        if (state < 2 && !--err) return 1;   /* timeout: write not done */
    }
    return 0;
}


uint8 PCM3060_Init(void) {
    I2S_Start();
    DmaRxInit();
    DmaTxInit();
    return PCM3060_Stop();
}

void PCM3060_Start(void) {
    PCM3060_SetRegister(0x40, 0xC0); // Wakeup
    PCM3060_SetRegister(0x45, 0x80); // Slow rolloff filter
    PCM3060_SetRegister(0x41, 0xff); //Set the volume to full
    PCM3060_SetRegister(0x42, 0xff); //Set the volume to full
    DmaRxStart();
    DmaTxStart();
    I2S_EnableRx();
    I2S_EnableTx();
}

uint8 PCM3060_Stop(void) {
    uint8 ret;
    ret = PCM3060_SetRegister(0x40, 0xF0); // Sleep
    I2S_DisableRx();
    I2S_DisableTx();
    CyDmaChDisable(RxI2S_Stage_DmaHandle);
    CyDmaChDisable(RxI2S_Buff_DmaHandle);
    CyDmaChDisable(TxI2S_Stage_DmaHandle);
    CyDmaChDisable(TxI2S_Buff_DmaHandle);
    CyDmaChDisable(TxI2S_Zero_DmaHandle);
    I2S_ClearRxFIFO();
    I2S_ClearTxFIFO();
    return ret;
}

