/*
 *  --------------------------------------------------------------------------
 *
 *                                Framework RKH
 *                                -------------
 *
 *            State-machine framework for reactive embedded systems
 *
 *                      Copyright (C) 2010 Leandro Francucci.
 *          All rights reserved. Protected by international copyright laws.
 *
 *
 *  RKH is free software: you can redistribute it and/or modify it under the
 *  terms of the GNU General Public License as published by the Free Software
 *  Foundation, either version 3 of the License, or (at your option) any
 *  later version.
 *
 *  RKH is distributed in the hope that it will be useful, but WITHOUT ANY
 *  WARRANTY; without even the implied warranty of MERCHANTABILITY or
 *  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 *  more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with RKH, see copying.txt file.
 *
 *  Contact information:
 *  RKH web site:   http://sourceforge.net/projects/rkh-reactivesys/
 *  e-mail:         francuccilea@gmail.com
 *  ---------------------------------------------------------------------------
 */

/**
 *  \file       hook.c
 *  \brief      RKH hooks functions for EDU-CIAA-NXP
 *
 *  \ingroup    bsp
 */

/* -------------------------- Development history -------------------------- */
/*
 *  2017.04.14  DaBa  v2.4.05  Initial version
 */

/* -------------------------------- Authors -------------------------------- */
/*
 *  DaBa  Dario Bali�a     db@vortexmakes.com
 */
/* --------------------------------- Notes --------------------------------- */
/* ----------------------------- Include files ----------------------------- */
#include <stdio.h>
#include "rkh.h"
#include "bsp-salt.h"
#include "sapi_datatypes.h"
#include "sapi_tick.h"
#include "lwip.h"
#include "tcp-mqttprot.h"


RKH_THIS_MODULE

/* ----------------------------- Local macros ------------------------------ */
/* ------------------------------- Constants ------------------------------- */
#define BSP_TICK_RATE_MS    (100000/RKH_CFG_FWK_TICK_RATE_HZ)

/* ---------------------------- Local data types --------------------------- */
/* ---------------------------- Global variables --------------------------- */
/* ---------------------------- Local variables ---------------------------- */
//  TODO: is it ok to do not use the preprocessor object-value?
//  #if defined(RKH_USE_TRC_SENDER)
//  static rui8_t rkhtick;
//  #endif

static rui8_t rkhtick;
/* ----------------------- Local function prototypes ----------------------- */
static bool_t tickHook(void *p);

/* ---------------------------- Local functions ---------------------------- */
static bool_t
tickHook(void *p)
{
    RKH_TIM_TICK(&rkhtick);
    return 0;
}



/* ---------------------------- Global functions --------------------------- */
void
rkh_hook_start(void)
{
    tickConfig(BSP_TICK_RATE_MS, NULL);  // Using the same interface as before
    RKH_TR_FWK_ACTOR(&rkhtick, "rkhtick");
}

void
rkh_hook_exit(void)
{
    RKH_TRC_FLUSH();
}

void
rkh_hook_timetick(void)
{
    //  printf("rkh_hook_timetick \n");
    bsp_timeTick();
}

void
rkh_hook_idle(void)             // called within critical section
{
    /*
     * RKH calls this hook with interrupts disabled. lwIP processing may
     * reconfigure the Ethernet MAC on a link change (HAL_ETH_Start/Stop), and
     * the HAL waits there with HAL_Delay(), which needs the SysTick interrupt:
     * with interrupts disabled the tick never advances and the firmware
     * freezes. Enable interrupts before running lwIP.
     */
    RKH_ENA_INTERRUPT();
    MX_LWIP_Process();
    MX_LWIP_Process();
#ifdef SALT_ENABLE_IWDG
    IWDG->KR = 0xAAAA;      /* refresh the independent watchdog */
#endif
    RKH_TRC_FLUSH();

}

/* ------------------------------ File footer ------------------------------ */