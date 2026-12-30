/**
 *  \file       tcp-mqttProt.c
 *  \brief      MQTT Client.
 */

/* --------------------------------- Notes --------------------------------- */
/* ----------------------------- Include files ----------------------------- */
#include <stdio.h>
#include <string.h>
#include "rkh.h"
#include "rkhtmr.h"
#include "epoch.h"
#include "date.h"
#include "bsp-salt.h"

#include "salt-signals.h"
#include "wolfssl-tcp-conmgr.h"
#include "mqttc.h"

#include "tcp-mqttprot.h"

#include "heartbeats.h"
#include "heartbeats_codec.h"
#include "jWrite.h"
#include "mqtt-configuration.h"
#include "stm32f4xx_nucleo_144.h"

/* ----------------------------- Local macros ------------------------------ */
/* ......................... Declares active object ........................ */
typedef struct TCP_MQTTProt TCP_MQTTProt;

/* ................... Declares states and pseudostates .................... */
RKH_DCLR_BASIC_STATE Client_Idle, Client_TryConnect,
        Client_AwaitingAck, Client_WaitToPublish,
        Client_WaitToUse0, Client_WaitToUse1;
RKH_DCLR_COMP_STATE  Client_Connected;

RKH_DCLR_CHOICE_STATE Client_C7, Client_C15, Client_C20;


/* ........................ Declares initial action ........................ */
static void init(TCP_MQTTProt *const me, RKH_EVT_T *pe);
/* ........................ Declares effect actions ........................ */
static void publish(TCP_MQTTProt *const me, RKH_EVT_T *pe);


static void processReceivedData(TCP_MQTTProt *const me, RKH_EVT_T *pe);
static void requestReconnect(TCP_MQTTProt *const me, RKH_EVT_T *pe);

/*
 * TODO
 *
 * 1. downcast TcpNetConnectedEvt from tcpConMgr -> tcpMqttProt sma fifo post
 * 2. assign tcp_pcb * tpcb from TcpNetConnectedEvt to mqttc_pal_socket_handle  sockfd of TCP_MQTTProt
 * 3. am i missing something ?
 *
 */
static void downcastNetConnectedEvt(TCP_MQTTProt *const me, RKH_EVT_T *pe);


/* ......................... Declares entry actions ........................ */
static void enAwaitingAck(TCP_MQTTProt *const me, RKH_EVT_T *pe);
static void brokerConnect(TCP_MQTTProt *const me, RKH_EVT_T *pe);
static void enWaitToPublish(TCP_MQTTProt *const me, RKH_EVT_T *pe);

static void enConnected(TCP_MQTTProt  * const me, RKH_EVT_T * pe);

/* ......................... Declares exit actions ......................... */
static void exAwaitingAck(TCP_MQTTProt *const me, RKH_EVT_T *pe);
static void exWaitToPublish(TCP_MQTTProt *const me, RKH_EVT_T *pe);

/* ............................ Declares guards ............................ */
static rbool_t isConnectOk(const RKH_SM_T *me, RKH_EVT_T *pe);
static rbool_t isLocked(const RKH_SM_T *me, RKH_EVT_T *pe);


/* ........................ States and pseudostates ........................ */

RKH_CREATE_BASIC_STATE(Client_Idle, NULL, NULL, RKH_ROOT, NULL);
RKH_CREATE_TRANS_TABLE(Client_Idle)
                RKH_TRREG(evNetConnected, NULL, downcastNetConnectedEvt, &Client_Connected),
RKH_END_TRANS_TABLE

RKH_CREATE_COMP_REGION_STATE(Client_Connected, enConnected, NULL, RKH_ROOT,
                             &Client_C15, NULL,
                             RKH_NO_HISTORY, NULL, NULL, NULL, NULL);
RKH_CREATE_TRANS_TABLE(Client_Connected)
                RKH_TRREG(evNetDisconnected, NULL, NULL, &Client_Idle),
                RKH_TRINT(evReceived, NULL, processReceivedData),
RKH_END_TRANS_TABLE

RKH_CREATE_BASIC_STATE(Client_TryConnect, brokerConnect, NULL,
                       &Client_Connected, NULL);
RKH_CREATE_TRANS_TABLE(Client_TryConnect)
                RKH_TRCOMPLETION(NULL, NULL, &Client_C7),
RKH_END_TRANS_TABLE

RKH_CREATE_BASIC_STATE(Client_AwaitingAck, enAwaitingAck, exAwaitingAck, &Client_Connected, NULL);
RKH_CREATE_TRANS_TABLE(Client_AwaitingAck)
                // TODO:
                //  think how do i'll replace this evConnAccepted because mqttc's new version do not has connack_response_callback in the mqttc_client
                //  now CONN ACK is handled by mqttc_sync function
                //  PROPOSAL:
                //  create an entryFunction that calls mqttc_sync() and the triggers evConnAccepted
                //  CHECK: enAwaitingAck function
                RKH_TRREG(evConnAccepted, NULL, NULL, &Client_WaitToPublish),

                // CHECK: enAwaitingAck function
                RKH_TRREG(evWaitConnectTout, NULL, requestReconnect, &Client_Idle), // TODO: original Client_ConnectedFinal

                // TODO: as in evConnAccepted, it resolves to post evConnRefused on the connack_response_callback function
                RKH_TRREG(evConnRefused, NULL, requestReconnect, &Client_Idle), // TODO: original Client_ConnectedFinal
RKH_END_TRANS_TABLE

// TODO: take enWaitToPublish and exWaitToPublish from mqttProt.c
RKH_CREATE_BASIC_STATE(Client_WaitToPublish, enWaitToPublish, exWaitToPublish,
                       &Client_Connected, NULL);
RKH_CREATE_TRANS_TABLE(Client_WaitToPublish)
                // TODO: when the timer finish it triggers evWaitPublishTout. check RKH_TMR_INIT arguments in enWaitToPublish
                RKH_TRREG(evWaitPublishTout, NULL, NULL, &Client_C20),
RKH_END_TRANS_TABLE

RKH_CREATE_BASIC_STATE(Client_WaitToUse0, NULL, NULL, &Client_Connected, NULL);
RKH_CREATE_TRANS_TABLE(Client_WaitToUse0)
                RKH_TRREG(evUnlocked, NULL, NULL, &Client_TryConnect),
RKH_END_TRANS_TABLE

RKH_CREATE_BASIC_STATE(Client_WaitToUse1, NULL, NULL, &Client_Connected, NULL);
RKH_CREATE_TRANS_TABLE(Client_WaitToUse1)
                RKH_TRREG(evUnlocked, NULL, publish, &Client_WaitToPublish),
                RKH_TRREG(evUnlocked, NULL, NULL, &Client_WaitToPublish),
RKH_END_TRANS_TABLE


RKH_CREATE_CHOICE_STATE(Client_C7);
RKH_CREATE_BRANCH_TABLE(Client_C7)
                RKH_BRANCH(isConnectOk, NULL, &Client_AwaitingAck),
                RKH_BRANCH(ELSE,        requestReconnect, &Client_Idle), // TODO: original Client_ConnectedFinal
RKH_END_BRANCH_TABLE

RKH_CREATE_CHOICE_STATE(Client_C15);
RKH_CREATE_BRANCH_TABLE(Client_C15)
                // TODO: mock-up isLocked to return true and force to ELSE condition every time.
                RKH_BRANCH(isLocked, NULL, &Client_WaitToUse0),
                RKH_BRANCH(ELSE,     NULL, &Client_TryConnect),
RKH_END_BRANCH_TABLE

RKH_CREATE_CHOICE_STATE(Client_C20);
RKH_CREATE_BRANCH_TABLE(Client_C20)
                // TODO: mock-up isLocked to return true and force to ELSE condition every time.
                RKH_BRANCH(isLocked, NULL,      &Client_WaitToUse1),

                // TODO: take publish function from mqttProt.c
                // TODO RKH_BRANCH(ELSE,     NULL,   &Client_WaitToPublish),
                RKH_BRANCH(ELSE,     publish,   &Client_WaitToPublish),
RKH_END_BRANCH_TABLE





/* ............................. Active object ............................. */

struct TCP_MQTTProt
{
    RKH_SMA_T ao;               /* Base structure */
    RKHSmaVtbl vtbl;            /* Virtual table */

    //  SyncRegion itsSyncRegion;   /* Sync orthogonal region */

    RKH_TMR_T publishTmr;
    RKH_TMR_T tryConnTmr;

    struct mqttc_client mqttc_client;
    uint8_t sendbuf[2048];  /* sendbuf should be large enough to hold */
    /* multiple whole mqtt messages */
    uint8_t recvbuf[1024];  /* recvbuf should be large enough any whole */

    /* mqtt message expected to be received */
    enum MQTTErrors operRes;
    TCP_MQTTProtCfg * config;
    TCP_MQTTProtPublish publisher;
    const char * errorStr;

    mqttc_pal_socket_handle sockfd;
};

RKH_SMA_CREATE(TCP_MQTTProt, tcpMqttProt, 2, HCAL, &Client_Idle, init, NULL);
RKH_SMA_DEF_PTR(tcpMqttProt);


/* ------------------------------- Constants ------------------------------- */
static const TCP_MQTTProtCfg configDft =
        {
                60,
                5,
                400,
                0,
                "publishing_cLient",
                "date_time"
        };

/* ---------------------------- Local data types --------------------------- */
typedef struct ConnRefusedEvt ConnRefusedEvt;
struct ConnRefusedEvt
{
    RKH_EVT_T evt;
    enum MQTTConnackReturnCode code;
};

/* ---------------------------- Global variables --------------------------- */

/* ---------------------------- Local variables ---------------------------- */
static RKH_ROM_STATIC_EVENT(evWaitConnectToutObj, evWaitConnectTout);
static RKH_ROM_STATIC_EVENT(evWaitPublishToutObj, evWaitPublishTout);
static RKH_ROM_STATIC_EVENT(evWaitSyncToutObj, evWaitSyncTout);
static RKH_ROM_STATIC_EVENT(evRecvObj, evRecv);
static RKH_ROM_STATIC_EVENT(evActivateObj, evActivate);
static RKH_ROM_STATIC_EVENT(evDeactivateObj, evDeactivate);
static RKH_ROM_STATIC_EVENT(evConnAcceptedObj, evConnAccepted);
static RKH_ROM_STATIC_EVENT(evUnlockedObj, evUnlocked);
static RKH_ROM_STATIC_EVENT(evRestartObj, evRestart);
static RKH_ROM_STATIC_EVENT(evErrorObj, evError);  /* asks the connection manager to reconnect */

static RKH_ROM_STATIC_EVENT(e_Ok, evOk);

static WolfSslTcpSendEvt evSendObj;
static ConnRefusedEvt evConnRefusedObj;

/* ----------------------- Local function prototypes ----------------------- */
/* ---------------------------- Local functions ---------------------------- */

RKH_DCLR_CHOICE_STATE Client_C7, Client_C15, Client_C20;

static rui16_t
pubDft(AppData *appMsg)
{
    //  printf("\n tcp-mqttprot | pubDft \n");

    static char application_message[128];
    Epoch timer;
    char timebuf[26];
    Time tm_info;

    if (appMsg != (AppData *)0)
    {
        timer = epoch_get();
        mk_date(timer, &tm_info);
        tm_info.tm_hour -= 3; /* GMT-3 (BsAs) */
        str_time(timebuf, &tm_info);
        snprintf(application_message, sizeof(application_message),
                 "The time is %s", timebuf);
        appMsg->data = (rui8_t *)application_message;
        appMsg->size = (rui16_t)strlen(application_message) + 1;
    }
    return 0;
}

static int
configClient(TCP_MQTTProt * const me, TCP_MQTTProtCfg * config)
{
    //  printf("\n tcp-mqttprot | configClient \n");

    int result = 1;

    if (config->publishTime != 0 ||
        config->syncTime != 0 ||
        config->keepAlive != 0 ||
        strlen(config->stateTopic) > 0 ||
        strlen(config->clientId) > 0)
    {
        result = 0;
        me->config = config;
    }
    else
    {
        me->config = (TCP_MQTTProtCfg *)&configDft;
    }

    return result;
}

static void
dispatch(RKH_SMA_T *me, void *arg)
{
    //  printf("\n tcp-mqttprot | dispatch \n");

    rkh_sm_dispatch((RKH_SM_T *)me, (RKH_EVT_T *)arg);
}

/* ............................ Initial action ............................. */
static void
init(TCP_MQTTProt * const me, RKH_EVT_T *pe)
{
    (void)pe;

    //  printf("\n tcp-mqttprot | init  \n");

    RKH_SET_STATIC_EVENT(RKH_UPCAST(RKH_EVT_T, &evSendObj), evSend);
    RKH_SET_STATIC_EVENT(RKH_UPCAST(RKH_EVT_T, &evConnRefusedObj),
                         evConnRefused);

    //  me->mqttc_client.reconnect_callback = reconnect_callback(&me->mqttc_client, (void *) me);
    //  me->mqttc_client.reconnect_state =

    //TODO: replace by mqttc_sync function were it's needed
    //  me->mqttc_client.connack_response_callback = connack_response_callback;

    // TODO: uncomment when add syncRegion state machine
    //  rkh_sm_init(RKH_UPCAST(RKH_SM_T, &me->itsSyncRegion));


    me->config->discoveryEstablished = false;


}


/* ............................ Effect actions ............................. */
/*
 * A socket-level error is permanent for the MQTT-C client (the error is sticky):
 * the connection has to be rebuilt, so the connection manager is asked to reconnect.
 */
static rbool_t
isFatalMqttError(enum MQTTErrors err)
{
    return (err == MQTT_ERROR_SOCKET_ERROR || err == MQTT_ERROR_CONNECTION_CLOSED);
}

static void
requestReconnect(TCP_MQTTProt *const me, RKH_EVT_T *pe)
{
    (void)pe;
    printf("MQTT connection failed, requesting reconnection\n");
    RKH_SMA_POST_FIFO(wolfSslTcpConMgr, RKH_UPCAST(RKH_EVT_T, &evErrorObj), me);
}

/* Publishes the device status. It is retained, so that a subscriber never sees a stale 'offline' (LWT) of a connected device. */
static void
publishStatus(TCP_MQTTProt *const me)
{
    AppData statusAppMsg;
    rui16_t pubStatusTime = 0;

    pubStatusTime = serialize_device_status(&statusAppMsg);
    (void)pubStatusTime;

    me->operRes = mqttc_publish(&me->mqttc_client,
                                me->config->statusTopic,  // Use new config field
                                statusAppMsg.data,
                                statusAppMsg.size,
                                ((me->config->qos << 1) & 0x06) | 0x01);  /* retain */

    if (me->operRes != MQTT_OK) {
        printf("STATUS publish failed: %d\n", me->operRes);
    } else {
        printf("STATUS published successfully\n");
    }
}

static void
publish(TCP_MQTTProt *const me, RKH_EVT_T *pe)
{
    //  printf("\n tcp-mqttprot | publish \n");

    mqttc_sync(&me->mqttc_client);
    if (me->mqttc_client.error != MQTT_OK) {
        printf("PUBLISH ERROR ------> %d %s \n", me->mqttc_client.error, mqttc_error_str(me->mqttc_client.error));
    }


    //                                   STATE MESSAGE
    AppData appMsg;
    rui16_t pubTime = 0;

    pubTime = (*me->publisher)(&appMsg);
    if (pubTime != 0)
    {
        me->config->publishTime = pubTime;
    }
    me->operRes = mqttc_publish(&me->mqttc_client,
                               me->config->stateTopic,
                               appMsg.data,
                               appMsg.size,
                               (me->config->qos << 1) & 0x06);


    if (me->operRes != MQTT_OK) {
        printf("STATE publish failed: %d \n", me->operRes);
    } else {
        printf("STATE published successful \n");
    }

    //                                   STATUS MESSAGE
    publishStatus(me);

    if (isFatalMqttError(me->mqttc_client.error) || isFatalMqttError(me->operRes)) {
        requestReconnect(me, pe);
    }
}



static void processReceivedData(TCP_MQTTProt *const me, RKH_EVT_T *pe) {

    // printf("tcp-mqttprot | Processing received MQTT data\n");
    WolfSslTcpReceiveEvt * evt = RKH_DOWNCAST(WolfSslTcpReceiveEvt, pe);

    // Call mqttc_sync to process any received MQTT message
    enum MQTTErrors sync_error = mqttc_sync(&me->mqttc_client);
    if (isFatalMqttError(sync_error) || isFatalMqttError(me->mqttc_client.error)) {
        requestReconnect(me, pe);
    }

    /*
    if (sync_error == MQTT_OK) {
        printf("tcp-mqttprot | MQTT sync successful\n");
    } else {
        printf("tcp-mqttprot | MQTT sync failed: %s\n", mqttc_error_str(sync_error));
    }
     */

    // Send acknowledgment back to the TCP state machine
    RKH_SMA_POST_FIFO(wolfSslTcpConMgr, RKH_UPCAST(RKH_EVT_T, &e_Ok), me);

}

static void downcastNetConnectedEvt(TCP_MQTTProt *const me, RKH_EVT_T *pe)
{
    //  printf("\n tcp-mqttprot | downcastNetConnectedEvt \n");

    WolfSslTcpSocketConnectedEvt * evt = RKH_DOWNCAST(WolfSslTcpSocketConnectedEvt, pe);

    me->sockfd = evt->tpcb;
}

/* ............................. Entry actions ............................. */
static void
enAwaitingAck(TCP_MQTTProt * const me, RKH_EVT_T * pe)
{
    //  printf("\n tcp-mqttprot | entry Awaiting Ack \n");

    enum MQTTErrors mqtt_error;
    rui16_t connection_timer = 2;    // in secs

    RKH_TMR_INIT(&me->tryConnTmr, &evWaitConnectToutObj, NULL);
    RKH_TMR_ONESHOT(&me->tryConnTmr, RKH_UPCAST(RKH_SMA_T, me),
                    RKH_TIME_SEC(connection_timer));

    if (me->mqttc_client.error == MQTT_OK) {

        //  printf("tcp-mqttprot | entry Awaiting Ack MQTT_OK \n");
        RKH_SMA_POST_FIFO(tcpMqttProt, RKH_UPCAST(RKH_EVT_T , &evConnAcceptedObj), me);

    } else {

        //  printf("tcp-mqttprot | entry Awaiting Ack not MQTT_OK \n");
        RKH_SMA_POST_FIFO(tcpMqttProt, RKH_UPCAST(RKH_EVT_T , &evConnRefusedObj), me);
    }
}

static void
enConnected(TCP_MQTTProt  * const me, RKH_EVT_T * pe) {
    //  printf("\n tcp-mqttprot | connected \n");

    /*
     * No mqttc_sync() here. On a reconnection the client still holds the previous session
     * (unacknowledged SUBSCRIBE / QoS1 PUBLISH): syncing it now retransmits those packets over
     * the new TLS session before CONNECT, the broker drops the connection ("first packet not
     * CONNECT") and the node loops forever. brokerConnect() re-initialises the client and syncs
     * right after queuing CONNECT, so CONNECT is always the first packet of every session.
     */
    (void)me;
    (void)pe;
}

static void
brokerConnect(TCP_MQTTProt *const me, RKH_EVT_T *pe)
{
    //  printf("\n tcp-mqttprot | brokerConnect \n");

    enum MQTTErrors mqtt_error;

    mqtt_error = mqttc_init(&me->mqttc_client, me->sockfd, me->sendbuf, sizeof(me->sendbuf),
                            me->recvbuf, sizeof(me->recvbuf),
                            me->config->callback);
    //  printf("mqttc_init %d %s \n", mqtt_error, mqttc_error_str(mqtt_error));

    if (mqtt_error != MQTT_OK) {
        printf("MQTT-C init failed %d \n", mqtt_error);
    }

    /* LWT payload: mismo formato que heartbeat, señala una desconexión no planeada */
    static char lwt_payload[128];
    snprintf(lwt_payload, sizeof(lwt_payload),
             "{\"client_id\":\"%s\",\"health\":\"offline\",\"reason\":\"unexpected_disconnect\"}",
             me->config->clientId);

    mqtt_error = mqttc_connect(&me->mqttc_client,
                               me->config->clientId,
                               me->config->statusTopic,
                               lwt_payload,
                               strlen(lwt_payload),
                               HIVE_MQ_USERNAME, HIVE_MQ_PASSWORD,
                               MQTT_CONNECT_CLEAN_SESSION | MQTT_CONNECT_WILL_FLAG |
                               MQTT_CONNECT_WILL_QOS_1 | MQTT_CONNECT_WILL_RETAIN,
                               me->config->keepAlive);
    //   printf("mqttc_connect %d %s \n", mqtt_error, mqttc_error_str(mqtt_error));

    if (mqtt_error != MQTT_OK) {
        printf("MQTT-C connect failed %d \n", mqtt_error);
    }

    // mqttc_sync: Handles CONNACK first, establishing the connection.
    mqtt_error = mqttc_sync(&me->mqttc_client);
    if (mqtt_error != MQTT_OK) {
        printf("MQTT-C sync failed %d \n", mqtt_error);
    }

    // If either publish or subscribe fails, operRes is updated, potentially causing isConnectOk
    // to fail and transition to Client_Idle.
    me->operRes = mqtt_error;
    me->errorStr = mqttc_error_str(me->operRes);

    if (mqtt_error == MQTT_OK) {
        // NEW: Publish auto-discovery message only if not already done
        if (!me->config->discoveryEstablished) {

            char discovery_payload[512];  // Buffer for JSON (adjust if needed)

            // Use jWrite to build the payload, replicating style from heartbeats_codec.c and publisher.c
            jwOpen(discovery_payload, sizeof(discovery_payload), JW_OBJECT, JW_COMPACT);


            jwObj_string("seriesNumber", me->config->clientId);
            jwObj_object("topics");
                jwObj_string("state", me->config->stateTopic);
                jwObj_string("command", me->config->commandTopic);
                jwObj_string("status", me->config->statusTopic);
            jwEnd();
            jwObj_array("ports");
                jwArr_string("");  // Empty string in array
            jwEnd();
            jwObj_string( "firmwareVersion", "v2.0.1" );

            int jw_err = jwClose();  // Close and check for errors
            if (jw_err != JWRITE_OK) {
                printf("jWrite error in discovery payload: %d\n", jw_err);
                me->operRes = MQTT_ERROR_UNKNOWN;  // Or appropriate error code
                return;
            }

            // Publish to discoveryTopic with QoS=1 and retain=true
            mqtt_error = mqttc_publish(&me->mqttc_client,
                                       me->config->discoveryTopic,
                                       discovery_payload,
                                       strlen(discovery_payload),
                                       (1 << 1) | (1 << 0));  // QoS=1 (bit 1), retain=1 (bit 0)

            if (mqtt_error != MQTT_OK) {

                printf("Discovery publish failed: %d %s\n", mqtt_error, mqttc_error_str(mqtt_error));
                me->operRes = mqtt_error;  // Update for state machine error handling
            } else {
                printf("Discovery published successfully to %s\n", me->config->discoveryTopic);
                me->config->discoveryEstablished = true;
            }

        }

        // The session is clean: the subscription must be made on EVERY connection, not only the first one
        if (me->operRes == MQTT_OK) {
            mqtt_error = mqttc_subscribe(&me->mqttc_client, me->config->commandTopic, 2);  // QoS=2 as in original
            if (mqtt_error != MQTT_OK) {
                printf("Subscribe to %s failed: %d %s\n", me->config->commandTopic, mqtt_error, mqttc_error_str(mqtt_error));
                me->operRes = mqtt_error;  // Update for error handling
            } else {
                printf("Subscribed successfully to %s\n", me->config->commandTopic);
            }
        }

        // Replace a retained 'offline' (LWT of a previous connection) right away
        if (me->operRes == MQTT_OK) {
            publishStatus(me);
        }
    }
}

static void
enWaitToPublish(TCP_MQTTProt * const me, RKH_EVT_T * pe) {
    //  printf("\n tcp-mqttprot | entry Wait To Publish \n");
    //  printf("Setting publish timer for %d seconds\n", me->config->publishTime);
    enum MQTTErrors sync_error;


    //  RKH_SMA_POST_FIFO(tcpMqttProt, RKH_UPCAST(RKH_EVT_T , &evWaitPublishToutObj), me);
    RKH_TMR_INIT(&me->publishTmr, &evWaitPublishToutObj, NULL);
    RKH_TMR_ONESHOT(&me->publishTmr, RKH_UPCAST(RKH_SMA_T, me), RKH_TIME_SEC(me->config->publishTime));
}


/* ............................. Exit actions .............................. */
static void
exAwaitingAck(TCP_MQTTProt *const me, RKH_EVT_T *pe)
{
    //  printf("\n tcp-mqttprot | exit Awaiting Ack \n");

    rkh_tmr_stop(&me->tryConnTmr);
}

static void
exWaitToPublish(TCP_MQTTProt *const me, RKH_EVT_T *pe)
{
    //  printf("\n tcp-mqttprot | exit Wait To Publish \n");

    rkh_tmr_stop(&me->publishTmr);
}


/* ................................ Guards ................................. */
static rbool_t
isLocked(const RKH_SM_T *me, RKH_EVT_T *pe)
{
    //  printf("\n tcp-mqttprot | isLocked \n");

    return false;
}

static rbool_t isConnectOk(const RKH_SM_T *me, RKH_EVT_T *pe)
{
    TCP_MQTTProt  * realMe = RKH_DOWNCAST(TCP_MQTTProt , me);
    //  printf("\n tcp-mqttprot | isConnectOk %d %s \n", realMe->operRes, mqttc_error_str(realMe->operRes));

    return realMe->operRes == MQTT_OK;
}

/* ---------------------------- Global functions --------------------------- */
void
TCP_MQTTProt_ctor(TCP_MQTTProtCfg * config, TCP_MQTTProtPublish publisher)
{
    //  printf("\n tcp-mqttprot | TCP_MQTTProt_ctor \n");
    TCP_MQTTProt * me;

    me = RKH_DOWNCAST(TCP_MQTTProt, tcpMqttProt);

    /* TODO: do i need a virtual task table and the dispatcher ?
      me->vtbl = rkhSmaVtbl;
      me->vtbl.task = dispatch;
      rkh_sma_ctor(RKH_UPCAST(RKH_SMA_T, me), &me->vtbl);
    */

    /*
     * TODO: syncRegion state machine initialization

      me->itsSyncRegion.itsMQTTProt = me;
      RKH_SM_INIT((RKH_SM_T *)&(me->itsSyncRegion), syncRegion, 0, HCAL,
                Sync_Idle, NULL, NULL);
        MQTTProt_syncRegion = (RKH_SM_T *)&(me->itsSyncRegion);
     */

    configClient(me, config);
    me->publisher = (publisher != (TCP_MQTTProtPublish)0) ? publisher : pubDft;

}
