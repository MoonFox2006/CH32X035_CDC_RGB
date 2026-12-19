/********************************** (C) COPYRIGHT *******************************
 * File Name          : usb_cdc_io.c
 * Description        : newlib syscall retarget for the USB CDC virtual serial
 *                      port: printf() output goes to CDC endpoint 3 (IN),
 *                      scanf()/getchar() input comes from CDC endpoint 2 (OUT).
 *********************************************************************************
 * Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
 * Attention: This software (modified or not) and binary are used for
 * microcontroller manufactured by Nanjing Qinheng Microelectronics.
 *******************************************************************************/

#include <errno.h>
#include "debug.h"
#include "ch32x035_usbfs_device.h"

/*********************************************************************
 * @fn      _write
 *
 * @brief   newlib stdout hook: every printf() byte goes to the USB CDC
 *          data IN endpoint.
 *
 * @param   fd   - file descriptor (unused)
 *          buf  - data produced by printf()
 *          size - number of bytes
 *
 * @return  number of bytes accepted.
 */
__attribute__((used))
int _write(int fd, char *buf, int size) {
    (void)fd;
    return (int)USB_CDC_Write((const uint8_t*)buf, (uint32_t)size);
}

/*********************************************************************
 * @fn      _read
 *
 * @brief   newlib stdin hook: scanf()/getchar() bytes come from the USB
 *          CDC data OUT endpoint. Blocks until data from the host exists.
 *
 * @param   fd   - file descriptor (unused)
 *          buf  - destination buffer
 *          size - buffer size
 *
 * @return  number of bytes read.
 */
__attribute__((used))
int _read(int fd, char *buf, int size) {
    uint32_t ret;

    (void)fd;
    ret = USB_CDC_Read((uint8_t*)buf, (uint32_t)size);
    if (ret == 0) {
        if (buf && (size > 0)) { // No data
            errno = EAGAIN;
            return -1;
        }
    }
    return (int)ret;
}
