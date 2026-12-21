#ifndef CONFIG_H
#define CONFIG_H

/* Account limitations */

#define USERNAME_MAX        32
#define PASSWORD_MAX        32

/* Event limitations */

#define EVENT_NAME_MAX      32
#define PLACE_MAX           128
#define DESCRIPTION_MAX     1024

/* Database */

#define INVALID_ID          0u
#define INITIAL_CAPACITY    16
#define DB_VERSION          1u
#define DB_MAGIC            "EVDB"

#define DB_PATH             "data/database.bin"
#define DB_TEMP_PATH        "data/database.tmp"

/* Networking */

#define SERVER_PORT         8080
#define SERVER_BACKLOG      16
#define MAX_CLIENTS         64

#define TCP_KEEPALIVE_IDLE     60  /* idle seconds before first probe   */
#define TCP_KEEPALIVE_INTERVAL 10  /* seconds between probes            */
#define TCP_KEEPALIVE_COUNT    6   /* unanswered probes = dead ~2 min   */

/* Input */

#define INPUT_BUFFER_SIZE   2048

/* Logging */

#define LOG_PATH            "data/activity.log"
#define LOG_QUEUE_SIZE      256
#define LOG_MESSAGE_SIZE    256

#endif
