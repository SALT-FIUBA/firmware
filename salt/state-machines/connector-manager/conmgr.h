
/* ----------------------------- Include files ----------------------------- */
#include "rkh.h"
#include "epoch.h"
#include "modmgr.h"
#include "gps.h"
#include "mqttc_pal.h"

/* ---------------------- External C language linkage ---------------------- */
#ifdef __cplusplus
extern "C" {
#endif

/* --------------------------------- Macros -------------------------------- */
/* -------------------------------- Constants ------------------------------ */

/**
 * Specifies time waiting for GSM modem first response.
 */
#define SYNC_DELAY_TIME     RKH_TIME_MS(1000)

/**
 * Specifies the maximum tries seeking for GSM modem response.
 */
#define MAX_SYNC_RETRY      10

/**
 * Specifies time waiting for GSM modem network registration.
 */
#define CHECK_REG_PERIOD   RKH_TIME_MS(2000)

/**
 * Specifies time waiting for GSM modem network registration.
 */
#define REGISTRATION_TIME   RKH_TIME_MS(90000)

/**
 * Specifies a time delay after general failure before to restart connection.
 */
#define FAILURE_TRY_DELAY   RKH_TIME_MS(10000)

/**
 * Specifies the maximum tries for setting APN configuration.
 */
#define MAX_CONFIG_RETRY    5

/**
 * Specifies the time waiting for Time Sync Message by Network.
 */
#define WAIT_NETCLOCK_TIME  RKH_TIME_MS(20000)

/**
 * Specifies a time delay after config error before to restart connection.
 */
#define CONFIG_TRY_DELAY    RKH_TIME_MS(3000)

/**
 * Specifies maximum server connection attemps.
 */
#define MAX_CONNECT_RETRY   3

/**
 * Base delay (ms) for exponential backoff between server connection attempts.
 * Delay sequence: BASE, BASE*2, BASE*4, ..., capped at MAX.
 */
#define CONNECT_BACKOFF_BASE_MS     5000u

/**
 * Maximum delay (ms) for exponential backoff between server connection
 * attempts.
 */
#define CONNECT_BACKOFF_MAX_MS      60000u

/**
 * Maximum jitter (ms) added to the backoff delay to spread reconnection
 * attempts across devices and avoid thundering herd on the broker.
 * The actual jitter per device is derived from the IMEI, so it is
 * deterministic but unique per unit.
 */
#define CONNECT_BACKOFF_JITTER_MAX_MS   2500u

/**
 * Specifies a time delay between server close and reopen.
 */
#define REOPEN_DELAY        RKH_TIME_MS(5000)

/**
 * Specifies connections status´s polling period.
 */
#define CONNSTATUS_PERIOD   RKH_TIME_MS(2000)

/**
 * Specifies connections status´s polling period.
 */
#define MAX_CONSTATUS_NORESP 2

/**
 * Specifies sizeof send / receive buffers.
 */
#define SEND_BUFF_SIZE      1024
#define RECV_BUFF_SIZE      1024

/**
 *  ImeiEvt process definitions
 */
#define IMEI_LENGTH         15
#define IMEI_BUF_SIZE       IMEI_LENGTH + 1

/**
 *  ImeiEvt process definitions
 */
#define OPER_LENGTH         10
#define OPER_BUF_SIZE       OPER_LENGTH + 1

/**
 * Specifies init delay period.
 */
#define INIT_PERIOD   RKH_TIME_MS(30000)


/**
 * knots to km/h convertion factor.
 */
#define KNOTS_KM_FACTOR   1.852


/**
 * GSM Network Provider and Connection specific configurations.
 */
/* .................................. APN .................................. */
#define MOVISTAR_OPERATOR       "72207"
#define MOVISTAR_APN_ADDR       "internet.gprs.unifon.com.ar"
#define MOVISTAR_APN_USER       "wap"
#define MOVISTAR_APN_PASS       "wap"

#define CLARO_OPERATOR          "722310"
#define CLARO_APN_ADDR          "internet.ctimovil.com.ar"
#define CLARO_APN_USER          "clarogprs"
#define CLARO_APN_PASS          "clarogprs999"

#define PERSONAL_OPERATOR       "72234"
#define PERSONAL_APN_ADDR       "datos.personal.com"
#define PERSONAL_APN_USER       "datos"
#define PERSONAL_APN_PASS       "datos"

/* .................................. SIM PIN .............................. */
#define SIM_PIN_NUMBER          1234

/* ................................. Server ................................ */
#define MOSQUITTO_SERVER        "test.mosquitto.org"
#define MOSQUITTO_PORT          "1883"

#define LINSSE_SERVER           "linsse.com.ar"
#define LINSSE_PORT             "2000"

#define AZURE_SERVER            "191.239.243.244"
#define AZURE_PORT              "1883"

#define SOFSE_SERVER            "gicsafe.sofse.gob.ar"
#define SOFSE_PORT              "1883"

#define DOCKLIGHT_SERVER        "181.230.72.86"
#define DOCKLIGHT_PORT          "33498"

#define HIVE_MQ_SERVER        "broker.hivemq.com"
#define HIVE_MQ_PORT          "1883"



#define CONNECTION_PROT         "TCP"
#define CONNECTION_DOMAIN       HIVE_MQ_SERVER
#define CONNECTION_PORT         HIVE_MQ_PORT

/* ................................ SaltSignals ................................ */
/* ........................ Declares active object ......................... */
RKH_SMA_DCLR(conMgr);

/* ------------------------------- Data types ------------------------------ */
typedef void (*GpsDataCallback)(GpsData *gpsData);

typedef struct SendEvt SendEvt;
struct SendEvt
{
    RKH_EVT_T evt;
    unsigned char buf[SEND_BUFF_SIZE];
    ruint size;
};

typedef struct ReceivedEvt ReceivedEvt;
struct ReceivedEvt
{
    RKH_EVT_T evt;
    unsigned char buf[RECV_BUFF_SIZE];
    ruint size;
};

typedef struct LocalTimeEvt LocalTimeEvt;
struct LocalTimeEvt
{
    ModMgrResp e;
    Time time;
};


typedef struct ImeiEvt ImeiEvt;
struct ImeiEvt
{
    ModMgrResp e;
    char buf[IMEI_BUF_SIZE];
};

typedef struct OperEvt OperEvt;
struct OperEvt
{
    ModMgrResp e;
    char buf[OPER_BUF_SIZE];
};

typedef struct SigLevelEvt SigLevelEvt;
struct SigLevelEvt
{
    ModMgrResp e;
    int value;
};


typedef struct GpsEvt GpsEvt;
struct GpsEvt
{
    ModMgrResp e;
    GpsData gpsData;
};

typedef struct NetConnectedEvt NetConnectedEvt;
struct NetConnectedEvt
{
    RKH_EVT_T evt;
    mqttc_pal_socket_handle sockfd;
};

/* -------------------------- External variables --------------------------- */
/* -------------------------- Function prototypes -------------------------- */
ReceivedEvt * ConMgr_ReceiveDataGetRef(void);
char * ConMgr_imei(void);
char * ConMgr_imeiSNR(void);
int ConMgr_sigLevel(void);