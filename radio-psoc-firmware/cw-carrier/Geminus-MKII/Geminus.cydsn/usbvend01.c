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
// 10/01/2016 Added support for Proficio
// 02/18/2017 Added support for native CW
// Copyright © 2015-2017 Omnia SDR

// Variable naming conventions:     E_<variable> -> Externally defined global
//                                  ff_<variable> -> Externally defined global stored in flash memory
//                                  ee_<variable> -> Externally defined global to be stored in EEPROM memory
//                                  l_<variable> -> locally defined variable
//                                  All UPPERCASE -> Define

#include <basic-plus.h>
#include <usbvend.h>

uint8 USBFS_InitNoDataControlTransfer(void);   // USBFS_pvt.h (2.157: 0x15 clear has no data)

/* ZADIG is defined only by build-zadig.py (the "-Zadig" files, for the libusb-win32 driver
 * installed by Zadig, e.g. for HDSDR): no MS OS descriptors, USB as before the WinUSB
 * version. The normal Creator build (the "-WinUSB" files) has the code below. */
#ifndef ZADIG
/* 2.158 no Zadig: MS OS 1.0 descriptors, so Windows binds its own WinUSB driver to interface 0
 * (control) on plug-in. The audio interfaces (1-3) keep the Windows audio driver. Same interface
 * GUID as the Black Pill (3.17+). Vendor code = USBFS_GET_EXTENDED_CONFIG_DESCRIPTOR (0x01, the
 * generated "MSFT100" string); 0x01 is no radio command. */
#define MSOS_VENDOR_CODE 0x01
static const uint8 CYCODE msos_compat_id[40] = {
    0x28, 0x00, 0x00, 0x00,                         /* dwLength 40 */
    0x00, 0x01,                                     /* bcdVersion 1.00 */
    0x04, 0x00,                                     /* wIndex 4 = extended compat ID */
    0x01,                                           /* bCount: one function */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,       /* reserved */
    0x00,                                           /* bFirstInterfaceNumber 0 (control) */
    0x01,                                           /* reserved, must be 1 */
    'W', 'I', 'N', 'U', 'S', 'B', 0x00, 0x00,       /* compatibleID */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, /* subCompatibleID */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00              /* reserved */
};
#define MSOS_U16(c) (c), 0x00
static const uint8 CYCODE msos_properties[146] = {
    0x92, 0x00, 0x00, 0x00,                         /* dwLength 146 */
    0x00, 0x01,                                     /* bcdVersion 1.00 */
    0x05, 0x00,                                     /* wIndex 5 = extended properties */
    0x01, 0x00,                                     /* wCount: one property */
    0x88, 0x00, 0x00, 0x00,                         /* dwSize 136 */
    0x07, 0x00, 0x00, 0x00,                         /* dwPropertyDataType 7 = REG_MULTI_SZ */
    0x2A, 0x00,                                     /* wPropertyNameLength 42 */
    MSOS_U16('D'), MSOS_U16('e'), MSOS_U16('v'), MSOS_U16('i'), MSOS_U16('c'), MSOS_U16('e'),
    MSOS_U16('I'), MSOS_U16('n'), MSOS_U16('t'), MSOS_U16('e'), MSOS_U16('r'), MSOS_U16('f'),
    MSOS_U16('a'), MSOS_U16('c'), MSOS_U16('e'), MSOS_U16('G'), MSOS_U16('U'), MSOS_U16('I'),
    MSOS_U16('D'), MSOS_U16('s'), MSOS_U16(0x00),
    0x50, 0x00, 0x00, 0x00,                         /* dwPropertyDataLength 80 */
    MSOS_U16('{'), MSOS_U16('0'), MSOS_U16('3'), MSOS_U16('9'), MSOS_U16('2'), MSOS_U16('A'),
    MSOS_U16('8'), MSOS_U16('7'), MSOS_U16('C'), MSOS_U16('-'), MSOS_U16('D'), MSOS_U16('D'),
    MSOS_U16('9'), MSOS_U16('5'), MSOS_U16('-'), MSOS_U16('4'), MSOS_U16('3'), MSOS_U16('3'),
    MSOS_U16('2'), MSOS_U16('-'), MSOS_U16('B'), MSOS_U16('3'), MSOS_U16('7'), MSOS_U16('A'),
    MSOS_U16('-'), MSOS_U16('7'), MSOS_U16('6'), MSOS_U16('E'), MSOS_U16('E'), MSOS_U16('3'),
    MSOS_U16('9'), MSOS_U16('A'), MSOS_U16('7'), MSOS_U16('1'), MSOS_U16('8'), MSOS_U16('2'),
    MSOS_U16('C'), MSOS_U16('}'), MSOS_U16(0x00), MSOS_U16(0x00)
};
#endif /* !ZADIG */
#define PPM_INT 0
#define PPM_DEC 1
#define PPM_INT_RECEIVED 0x01
#define PPM_DEC_RECEIVED 0x02

//extern struct band_volume E_band_and_volume[10];
uint32 result;
int32 PPM_result = 0;
int32 PPM_temp = 0;
uint8 E_dll_version = SI570_DLL;
static uint8_t ppm_start = 0;
static int32 proficio_temperature = 0;
/* Discard buffer for reboot OUT payloads (host often sends sizeof(int)=4). */
static uint8 E_reboot_pad[4];



int32 swap32_int(int32 original) CYREENTRANT {
    uint8 *r, *o;
    int32 ret;
    r = (void*)&ret;
    o = (void*)&original;
    r[0] = o[3];
    r[1] = o[2];
    r[2] = o[1];
    r[3] = o[0];
    return ret;
}


// Maps PSoC registers into one that looks like the AVR
uint8 emulated_register(void) {
    uint8 reg = 0, key;
    if (TX_Request) reg |= 0x10;
    //key = Status_Read();
    key = E_key_down;
    if (key & STATUS_KEY_0) reg |= 0x20;
    if (key & STATUS_KEY_1) reg |= 0x02;
    return reg;
}

uint8 USBFS_HandleVendorRqst(void)  //This called by the USBFS component.  This is an interrupt handler. 
{                                   //This Interrupt handler can not call other routines.  
    uint8 requestHandled = USBFS_FALSE;
    static uint8 l_cal_type, l_cal_band;   // CMD_CALIBRATION: wValue high / low byte (2.152)
    static uint16 l_cal_len;               // CMD_CALIBRATION: wLength
    static uint8 l_kb_hdr[2];              // CMD_KEYER_BOOT IN while not done: state, 0
    uint16 l_kb_len;                       // CMD_KEYER_BOOT OUT: wLength
    uint8 reqType, reqCmd;
    static int32 l_dec = 0;
    static int32 l_int = 0;
    uint8_t E_Potentia_temperature;
    static int8_t int_value = 0;
    
     
    reqType = CY_GET_REG8(USBFS_bmRequestType);
    reqCmd = CY_GET_REG8(USBFS_bRequest);
    
    //These send DATA TO the HOST 
    if ((reqType & USBFS_RQST_DIR_MASK) == USBFS_RQST_DIR_D2H)
    {
        switch (reqCmd)
        {
#ifndef ZADIG
            /* 2.158 no Zadig: Windows read string 0xEE ("MSFT100", vendor code 0x01, TopDesign
             * USBFS "Microsoft OS String" ticked) and now asks for the MS OS 1.0 descriptors:
             * wIndex 4 = compatible ID (interface 0 -> WINUSB), wIndex 5 = interface 0 properties
             * (DeviceInterfaceGUIDs). Anything else is not handled (stall). */
            case MSOS_VENDOR_CODE:
                if (CY_GET_REG8(USBFS_wIndexHi) != 0u) break;
                if (CY_GET_REG8(USBFS_wIndexLo) == 4u) {
                    USBFS_currentTD.pData = (volatile uint8 *)&msos_compat_id[0];
                    USBFS_currentTD.count = sizeof(msos_compat_id);
                    requestHandled  = USBFS_InitControlRead();
                } else if (CY_GET_REG8(USBFS_wIndexLo) == 5u && CY_GET_REG8(USBFS_wValueHi) == 0u) {
                    USBFS_currentTD.pData = (volatile uint8 *)&msos_properties[0];
                    USBFS_currentTD.count = sizeof(msos_properties);
                    requestHandled  = USBFS_InitControlRead();
                }
                break;
#endif /* !ZADIG */

            case 0x00: // CMD_GET_VERSION
                *(uint16*)&result = FIRMWARE_VERSION;
                USBFS_currentTD.pData = (void *)&result;
                USBFS_currentTD.count = 2;
                requestHandled  = USBFS_InitControlRead();
                break;
            case 0x02: // CMD_GET_PIN
                // used on the test tab in cfgsr
                *(uint8*)&result = emulated_register();
                result |= 0x08000000; // 3.3v indicator
                USBFS_currentTD.pData = (void *)&result;
                USBFS_currentTD.count = 1;
                requestHandled  = USBFS_InitControlRead();
                break;
            case 0x3A: // CMD_GET_FREQ
                USBFS_currentTD.pData = (void *)&Si570_LO;
                USBFS_currentTD.count = sizeof(Si570_LO);
                requestHandled  = USBFS_InitControlRead();
                break;
            case 0x3C: // CMD_GET_STARTUP
                result = swap32(SI570_STARTUP_FREQ * 0x0200000);
                USBFS_currentTD.pData = (void *)&result;
                USBFS_currentTD.count = sizeof(result);
                requestHandled  = USBFS_InitControlRead();
                break;
            case 0x3D: // CMD_GET_XTAL
                USBFS_currentTD.pData = (void *)&Si570_Xtal;
                USBFS_currentTD.count = sizeof(Si570_Xtal);
                requestHandled  = USBFS_InitControlRead();
                E_dll_version = SI570_DLL;
                break;
            case 0x3F: // CMD_GET_SI570
                USBFS_currentTD.pData = (void *)(Si570_Buf+2);
                USBFS_currentTD.count = 6;
                requestHandled  = USBFS_InitControlRead();
                break;
            case 0x50: // CMD_SET_USRP1
                if (CY_GET_REG8(USBFS_wValueLo) & 0x01){
                    TX_Request = 1;
                }
                else{
                    TX_Request = 0;
                }
                    
                //nobreak, returns key value
            case 0x51: // CMD_GET_CW_KEY
                *(uint8*)&result = emulated_register();
                USBFS_currentTD.pData = (void *)&result;
                USBFS_currentTD.count = 1;
                requestHandled  = USBFS_InitControlRead();
                break;
            case 0x20: // CMD_SET_SI570
                // Fake a reset!  Used for calibration.
                if (CY_GET_REG8(USBFS_wValueHi) == 0x87 && CY_GET_REG16(USBFS_wIndex) == 0x01) {
                    //Si570_Fake_Reset();
                    *(uint8*)&result = 0;
                    USBFS_currentTD.pData = (void *)&result;
                    USBFS_currentTD.count = 1;
                    requestHandled  = USBFS_InitControlRead();
                }
                break;
            case CMD_GET_KEY_DOWN:
                USBFS_currentTD.pData = (void *)&E_key_down;
                USBFS_currentTD.count = 1;
                requestHandled  = USBFS_InitControlRead();
                break;
                
            case CMD_GET_PTT:
                USBFS_currentTD.pData = (void *)&E_PTT;
                USBFS_currentTD.count = 1;
                requestHandled  = USBFS_InitControlRead();
                break;
                               
            case CMD_GET_TRANSCEIVER_TEMP:
                proficio_temperature = swap32_int(E_transceiver_temp);
                //*(uint16*)&result = FIRMWARE_VERSION;
                USBFS_currentTD.pData = (void *)&proficio_temperature;
                USBFS_currentTD.count = 4;
                requestHandled  = USBFS_InitControlRead();
                break;
                
            case CMD_GET_POTENTIA_TEMPERATURE:
                USBFS_currentTD.pData = (void *)&E_Potentia_temperature;
                USBFS_currentTD.count = 4;
                requestHandled  = USBFS_InitControlRead();
                break;
                
            case CMD_SET_XTAL_INT:
                int_value = ee_ppm_int;
                USBFS_currentTD.pData = (void *)&int_value;
                USBFS_currentTD.count = sizeof(int_value);
                requestHandled  = USBFS_InitControlRead();
                break;
                
            case CMD_GET_PPM_INT:
                PPM_temp = ee_ppm_int;
                PPM_result = swap32_int(PPM_temp);
                USBFS_currentTD.pData = (void *)&PPM_result;
                USBFS_currentTD.count = 2;
                requestHandled  = USBFS_InitControlRead();
                break;
                
            case CMD_GET_PPM_DEC:
                PPM_temp = ee_ppm_dec;
                PPM_result = swap32_int(PPM_temp);
                USBFS_currentTD.pData = (void *)&PPM_result;
                USBFS_currentTD.count = 2;
                requestHandled  = USBFS_InitControlRead();
                break;

            /* Per-band calibration read (calibration.c). Bad type / band: not handled (stall). */
            case CMD_CALIBRATION:
                l_cal_type = CY_GET_REG8(USBFS_wValueHi);
                l_cal_band = CY_GET_REG8(USBFS_wValueLo);
                USBFS_currentTD.count = 0;
                if (l_cal_type == CAL_TYPE_SAVE) {
                    USBFS_currentTD.pData = (void *)E_cal_status;
                    USBFS_currentTD.count = 2;
                } else if (l_cal_type == CAL_TYPE_VALID) {
                    USBFS_currentTD.pData = (void *)&E_cal.valid[0][0];
                    USBFS_currentTD.count = 6;
                } else if (l_cal_type == CAL_TYPE_QRO_VALID) {      // 2.164
                    USBFS_currentTD.pData = (void *)&E_cal_qro_valid[0];
                    USBFS_currentTD.count = 2;
                } else if (l_cal_band < CAL_BANDS) {
                    if (l_cal_type == CAL_TYPE_RX_IQ) {
                        USBFS_currentTD.pData = (void *)&E_cal.rx_iq[l_cal_band][0];
                        USBFS_currentTD.count = 4;
                    } else if (l_cal_type == CAL_TYPE_TX_IQ) {
                        USBFS_currentTD.pData = (void *)&E_cal.tx_iq[l_cal_band][0];
                        USBFS_currentTD.count = 4;
                    } else if (l_cal_type == CAL_TYPE_POWER) {
                        USBFS_currentTD.pData = (void *)&E_cal.power[l_cal_band][0];
                        USBFS_currentTD.count = 2;
                    } else if (l_cal_type == CAL_TYPE_QRO) {        // 2.164
                        USBFS_currentTD.pData = (void *)&E_cal_qro[l_cal_band][0];
                        USBFS_currentTD.count = 2;
                    }
                }
                if (USBFS_currentTD.count != 0) {
                    requestHandled  = USBFS_InitControlRead();
                }
                break;

            case CMD_SET_CW_CARRIER:    // 2.157 stored CW carrier: status byte (pcm3060.c)
                *(uint8*)&result = PCM3060_CarStatus();
                USBFS_currentTD.pData = (void *)&result;
                USBFS_currentTD.count = 1;
                requestHandled  = USBFS_InitControlRead();
                break;

            /* Keyer update (cw.c Keyer_Boot_Main): result of the last I2C pass-through.
             * The host only asks after its OUT has finished, so a request still marked
             * RECEIVING is complete: hand it to the main loop. Until it is done the host gets
             * [state, 0]; once done, E_kb_reply (state, count, bytes read). */
            case CMD_KEYER_BOOT:
                if (E_kb_state == KB_RECEIVING) E_kb_state = KB_PENDING;
                if (E_kb_state == KB_OK || E_kb_state == KB_FAIL) {
                    USBFS_currentTD.pData = (void *)E_kb_reply;
                    USBFS_currentTD.count = 2u + E_kb_reply[1];
                } else {
                    l_kb_hdr[0] = E_kb_state;
                    l_kb_hdr[1] = 0u;
                    USBFS_currentTD.pData = (void *)l_kb_hdr;
                    USBFS_currentTD.count = 2u;
                }
                requestHandled  = USBFS_InitControlRead();
                break;

            /*case CMD_SET_XTAL_DEC:
                USBFS_currentTD.pData = (void *)&ee_ppm_int;
                USBFS_currentTD.count = 1;
                requestHandled  = USBFS_InitControlRead();
                break;
                */
                
        }
    }
    
    //These receive DATA FROM the HOST
    if ((reqType & USBFS_RQST_DIR_MASK) == USBFS_RQST_DIR_H2D)
    {
        switch (reqCmd)
        {
            case CMD_SET_FREQ_REG: // CMD_SET_FREQ_REG
                USBFS_currentTD.pData = (void *)&Si570_OLD;
                USBFS_currentTD.count = 6;
                requestHandled  = USBFS_InitControlWrite();
                break;
            case CMD_SET_FREQ: // CMD_SET_FREQ
                USBFS_currentTD.pData = (void *)&Si570_LO;
                USBFS_currentTD.count = sizeof(Si570_LO);
                requestHandled  = USBFS_InitControlWrite();
                break;
            case CMD_SET_TX_FREQ: // 2.162: transmit LO
                USBFS_currentTD.pData = (void *)&Si570_TX_LO;
                USBFS_currentTD.count = sizeof(Si570_TX_LO);
                requestHandled  = USBFS_InitControlWrite();
                break;
            case CMD_SET_XTAL_INT: // CMD_SET_XTAL_INT Integer Part
                USBFS_currentTD.pData = (void *)&E_calibration_int;
                USBFS_currentTD.count = sizeof(E_calibration_int);
                requestHandled  = USBFS_InitControlWrite();
                l_int = E_calibration_int;
                E_PPM_needs_updated = E_PPM_needs_updated | PPM_INT_RECEIVED;
                break;
            case CMD_SET_XTAL_DEC: // CMD_SET_XTAL_DEC  Decimal Part
                USBFS_currentTD.pData = (void *)&E_calibration_dec;
                USBFS_currentTD.count = sizeof(E_calibration_dec);
                requestHandled  = USBFS_InitControlWrite();
                l_dec = E_calibration_dec;
                E_PPM_needs_updated = E_PPM_needs_updated | PPM_DEC_RECEIVED;
                //Set_PPM in settings.c will set to 0 (zero) when the PPM has been set in EEPROM
                break;
            case CMD_SET_PPM:
                USBFS_currentTD.pData = (void *)&E_ppm;
                USBFS_currentTD.count = sizeof(E_ppm);
                requestHandled  = USBFS_InitControlWrite();
                break;
            case DLL_VERSION: 
                USBFS_currentTD.pData = (void *)&E_dll_version;
                USBFS_currentTD.count = sizeof(E_dll_version);
                requestHandled  = USBFS_InitControlWrite();
                break;    
            case CMD_SET_TRANSVERTER: // Allow TX to 30MHz
                USBFS_currentTD.pData = (void *)&E_transverter;
                USBFS_currentTD.count = sizeof(E_transverter);
                requestHandled  = USBFS_InitControlWrite();
                //command_queue_add(CMD_SET_TRANSVERTER);
                break;
            case CMD_SET_PCB_VERSION: 
                USBFS_currentTD.pData = (void *)&E_pcb_version;
                USBFS_currentTD.count = sizeof(E_pcb_version);
                requestHandled  = USBFS_InitControlWrite();
                break;    
           case CMD_SET_PA_BYPASS: 
                USBFS_currentTD.pData = (void *)&E_Amplifier;
                USBFS_currentTD.count = sizeof(E_Amplifier);
                requestHandled  = USBFS_InitControlWrite();
                break;    
 
        //The following receive CW Mode setting commands and Parameters from the host computer
            case SET_CW_MODE:
                USBFS_currentTD.pData = (void *)&E_host_mode;
                USBFS_currentTD.count = sizeof(E_host_mode);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_QSK:
                USBFS_currentTD.pData = (void *)&E_QSK;
                USBFS_currentTD.count = sizeof(E_QSK);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_TX_HOLD:
                USBFS_currentTD.pData = (void *)&E_TX_Hold;
                USBFS_currentTD.count = sizeof(E_TX_Hold);
                requestHandled  = USBFS_InitControlWrite();
                break;
                        
            case CMD_SET_TRANSCEIVER_CW_PITCH: // Get the CW Pitch Index
                USBFS_currentTD.pData = (void *)&E_cw_pitch;
                USBFS_currentTD.count = sizeof(E_cw_pitch);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_KEYER_MODE:
                USBFS_currentTD.pData = (void *)&E_keyer_mode;
                USBFS_currentTD.count = sizeof(E_keyer_mode);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_CW_PADDLE:
                USBFS_currentTD.pData = (void *)&E_paddle;
                USBFS_currentTD.count = sizeof(E_paddle);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_SPACING:
                USBFS_currentTD.pData = (void *)&E_spacing;
                USBFS_currentTD.count = sizeof(E_spacing);
                requestHandled  = USBFS_InitControlWrite();
                break;

            /* Memory-play text WPM (Farnsworth gaps); same control-write style as SET_WPM */
            case SET_MEM_TEXT_WPM:
                USBFS_currentTD.pData = (void *)&E_mem_text_wpm;
                USBFS_currentTD.count = sizeof(E_mem_text_wpm);
                requestHandled  = USBFS_InitControlWrite();
                break;

            case SET_PADDLE_FARNSWORTH:
                USBFS_currentTD.pData = (void *)&E_paddle_farns;
                USBFS_currentTD.count = sizeof(E_paddle_farns);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_WEIGHT:
                USBFS_currentTD.pData = (void *)&E_weight;
                USBFS_currentTD.count = sizeof(E_weight);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_WPM:
                USBFS_currentTD.pData = (void *)&E_wpm;
                USBFS_currentTD.count = sizeof(E_wpm);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_SIDE_TONE:
                USBFS_currentTD.pData = (void *)&E_side_tone;
                USBFS_currentTD.count = sizeof(E_side_tone);
                requestHandled  = USBFS_InitControlWrite();
                break;
                
            case SET_KEYER_INSTALLED:
                USBFS_currentTD.pData = (void *)&E_keyer_installed;
                USBFS_currentTD.count = sizeof(E_keyer_installed);
                requestHandled  = USBFS_InitControlWrite();
                break;

            /*
             * PIC keyer CQ (0x9C). Control write 2 bytes into E_keyer_mem_pkt:
             *   [0]=param  [1]=seq (host increments each time so Configure_CW sees a change).
             * Same InitControlWrite style as SET_WPM (no zero-length OUT / USBFS_TRUE).
             */
            case CMD_SET_KEYER_MEMORY:
                USBFS_currentTD.pData = (void *)E_keyer_mem_pkt;
                USBFS_currentTD.count = 2;
                requestHandled = USBFS_InitControlWrite();
                break;

            /*
             * Per-band calibration set (calibration.c). The data stage lands straight in
             * E_cal, the band is marked valid and dirty here; Cal_Main() writes that band's
             * EEPROM row by itself (3.238, the PPM way). No save command (type 4 write stalls).
             * Exact length only: a wrong type / band / length is not handled (stall).
             */
            case CMD_CALIBRATION:
                l_cal_type = CY_GET_REG8(USBFS_wValueHi);
                l_cal_band = CY_GET_REG8(USBFS_wValueLo);
                l_cal_len = ((uint16)CY_GET_REG8(USBFS_lengthHi) << 8) | CY_GET_REG8(USBFS_length);
                if (l_cal_band >= CAL_BANDS) break;
                USBFS_currentTD.count = 0;
                if (l_cal_type == CAL_TYPE_RX_IQ && l_cal_len == 4) {
                    USBFS_currentTD.pData = (void *)&E_cal.rx_iq[l_cal_band][0];
                    USBFS_currentTD.count = 4;
                } else if (l_cal_type == CAL_TYPE_TX_IQ && l_cal_len == 4) {
                    USBFS_currentTD.pData = (void *)&E_cal.tx_iq[l_cal_band][0];
                    USBFS_currentTD.count = 4;
                } else if (l_cal_type == CAL_TYPE_POWER && l_cal_len == 2) {
                    USBFS_currentTD.pData = (void *)&E_cal.power[l_cal_band][0];
                    USBFS_currentTD.count = 2;
                } else if (l_cal_type == CAL_TYPE_QRO && l_cal_len == 2) {      // 2.164
                    USBFS_currentTD.pData = (void *)&E_cal_qro[l_cal_band][0];
                    USBFS_currentTD.count = 2;
                }
                if (USBFS_currentTD.count != 0) {
                    // valid mask = uint16 little endian: band 0-7 in byte 0, 8-11 in byte 1
                    if (l_cal_type == CAL_TYPE_QRO) {
                        E_cal_qro_valid[l_cal_band >> 3] |= (uint8)(1u << (l_cal_band & 7u));
                    } else {
                        E_cal.valid[l_cal_type - CAL_TYPE_RX_IQ][l_cal_band >> 3] |= (uint8)(1u << (l_cal_band & 7u));
                    }
                    E_cal_dirty[l_cal_band] = 1;
                    E_cal_quiet = CAL_QUIET_SET;
                    requestHandled = USBFS_InitControlWrite();
                }
                break;

            /*
             * Soft reboot / bootloader — do NOT call CySoftwareReset / Bootloadable_Load
             * here (USB ISR). Set flag; main loop performs the reset.
             */
            case CMD_REBOOT_APP:
                USBFS_currentTD.pData = (void *)&E_reboot_pad;
                USBFS_currentTD.count = sizeof(E_reboot_pad);
                requestHandled = USBFS_InitControlWrite();
                E_reboot_request = REBOOT_REQ_APP;
                break;

            case CMD_ENTER_BOOTLOADER:
                USBFS_currentTD.pData = (void *)&E_reboot_pad;
                USBFS_currentTD.count = sizeof(E_reboot_pad);
                requestHandled = USBFS_InitControlWrite();
                E_reboot_request = REBOOT_REQ_BOOTLOADER;
                break;

            /* Keyer update (cw.c Keyer_Boot_Main): store one I2C pass-through request.
             * wValue = I2C address (keyer app 0x40 or keyer bootloader 0x5C only), wIndex =
             * bytes to read after the write (0..16), data = bytes to write (0..18). Anything
             * else, or a request while one is still running: not handled (stall). */
            case CMD_KEYER_BOOT:
                l_kb_len = ((uint16)CY_GET_REG8(USBFS_lengthHi) << 8) | CY_GET_REG8(USBFS_length);
                if (E_kb_state == KB_RECEIVING || E_kb_state == KB_PENDING) break;
                if (CY_GET_REG8(USBFS_wValueHi) != 0u || CY_GET_REG8(USBFS_wIndexHi) != 0u) break;
                E_kb_addr = CY_GET_REG8(USBFS_wValueLo);
                if (E_kb_addr != KEYER_APP_ADDRESS && E_kb_addr != KEYER_BOOT_ADDRESS) break;
                if (CY_GET_REG8(USBFS_wIndexLo) > KB_MAX_RD || l_kb_len > KB_MAX_WR) break;
                E_kb_rlen = CY_GET_REG8(USBFS_wIndexLo);
                E_kb_wlen = (uint8)l_kb_len;
                E_kb_state = KB_RECEIVING;
                USBFS_currentTD.pData = (void *)E_kb_wbuf;
                USBFS_currentTD.count = E_kb_wlen;
                requestHandled = USBFS_InitControlWrite();
                break;


            /* 2.157 stored CW carrier (pcm3060.c): wValue 0..5 + 64 bytes = one piece;
             * wValue 0xFF, no data = forget the block. Anything else: not handled (stall). */
            case CMD_SET_CW_CARRIER:
                l_cal_len = ((uint16)CY_GET_REG8(USBFS_lengthHi) << 8) | CY_GET_REG8(USBFS_length);
                if (CY_GET_REG8(USBFS_wValueHi) != 0u) break;
                if (CY_GET_REG8(USBFS_wValueLo) == 0xFFu && l_cal_len == 0u) {
                    PCM3060_CarClear();
                    requestHandled = USBFS_InitNoDataControlTransfer();
                    break;
                }
                if (l_cal_len != CW_CARRIER_PIECE) break;
                USBFS_currentTD.pData = (void *)PCM3060_CarPiece(CY_GET_REG8(USBFS_wValueLo));
                if (USBFS_currentTD.pData == 0) break;
                USBFS_currentTD.count = CW_CARRIER_PIECE;
                requestHandled = USBFS_InitControlWrite();
                break;

        }//End switch (reqCmd)
    }//End if ((reqType & USBFS_RQST_DIR_MASK) == USBFS_RQST_DIR_D2H)
    return(requestHandled);
}

