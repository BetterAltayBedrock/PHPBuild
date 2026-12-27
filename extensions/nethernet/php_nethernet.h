/*
 * Copyright 2026 https://github.com/BetterAltayBedrock by JoseLuisHD
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file php_nethernet.h
 * @brief The nethernet extension: module entry and what its sources share.
 * @author https://github.com/BetterAltayBedrock by JoseLuisHD
 */

#ifndef PHP_NETHERNET_H
#define PHP_NETHERNET_H

#include "php.h"

#include "nethernet/nethernet.h"
#include "nethernet/watch.h"
#include "nethernet/log/logger.h"

/** @brief Version of the extension. */
#define PHP_NETHERNET_VERSION "0.1.0"

extern zend_module_entry nethernet_module_entry;
#define phpext_nethernet_ptr &nethernet_module_entry

/** @brief A Fiber waiting for something, or nothing. */
typedef struct php_nethernet_waiter {
    zend_object *fiber; /**< The suspended Fiber, with a reference, or NULL. */
} php_nethernet_waiter;

/** @brief A Fiber sleeping until a time. */
typedef struct php_nethernet_timer {
    uint64_t due_ms;    /**< Time it wakes at. */
    zend_object *fiber; /**< Fiber, with a reference. */
} php_nethernet_timer;

struct php_nethernet_link;

/** @brief A handle of the script watched by the runtime, as BetterAltay\Nethernet\Runtime::watch() made it. */
typedef struct php_nethernet_watch {
    struct php_nethernet_core *core; /**< Its runtime. */
    nethernet_watch *watch; /**< Watch of libnethernet, or NULL once the script closed the stream. */
    zval stream;            /**< The stream, kept while it is watched. */
    uint32_t id;            /**< Identifier the script knows it by, from 1. */
    uint32_t ready;         /**< Conditions reported since the last round, or zero. */
} php_nethernet_watch;

/** @brief Watches of a runtime and those that became ready in the round. */
typedef struct php_nethernet_watch_set {
    php_nethernet_watch **slots; /**< Watch of each identifier minus one, or NULL for a free one. */
    uint32_t capacity;    /**< Slots. */
    uint32_t count;       /**< Watches in use. */
    uint32_t *ready;      /**< Identifiers that became ready in the round. */
    uint32_t ready_count; /**< Identifiers in @c ready. */
} php_nethernet_watch_set;

/** @brief The logger callable of a runtime and the records waiting for it. */
typedef struct php_nethernet_log php_nethernet_log;

/** @brief What a Runtime object and everything it created share; it outlives the object while links remain. */
typedef struct php_nethernet_core {
    nethernet_runtime *runtime; /**< Runtime, or NULL once destroyed. */
    uint32_t references;        /**< The Runtime object and every link. */
    uint32_t waiting;           /**< Fibers suspended on this runtime. */
    bool stopping;              /**< stop() was called. */
    bool dying;                 /**< The runtime is being destroyed. */
    bool in_round;              /**< A round is running: the network, the Fibers it resumes or the logger. */
    bool exiting;               /**< A callback called exit(), which takes effect when the round ends. */
    bool bailed;                /**< A callback met a fatal error, which takes effect when the round ends. */
    zend_object **ready;        /**< Fibers to resume, each with a reference. */
    size_t ready_head;          /**< First Fiber queued. */
    size_t ready_count;         /**< Fibers queued. */
    size_t ready_capacity;      /**< Room of the queue. */
    zend_object *resumed;       /**< Fiber the runtime is resuming, until it notices, or NULL. */
    php_nethernet_timer *timers; /**< Sleeping Fibers. */
    size_t timer_count;    /**< Timers in use. */
    size_t timer_capacity; /**< Room for timers. */
    struct php_nethernet_link *links; /**< Every listener and session, linked through @c next. */
    php_nethernet_log *log;           /**< Logger of the runtime, or NULL. */
    php_nethernet_watch_set watches;  /**< Handles of the script that the runtime watches. */
} php_nethernet_core;

/** @brief Kind of a link. */
typedef enum php_nethernet_link_kind {
    PHP_NETHERNET_LINK_LISTENER = 0,
    PHP_NETHERNET_LINK_SESSION = 1,
    PHP_NETHERNET_LINK_ACCOUNT = 2,   /**< An Xbox account. */
    PHP_NETHERNET_LINK_OPERATION = 3, /**< A LAN scan or an endpoint query: it ends by itself. */
} php_nethernet_link_kind;

/** @brief One message waiting to be read. */
typedef struct php_nethernet_message {
    zend_string *data; /**< Bytes. */
    int channel;       /**< Channel it came on, a nethernet_channel. */
} php_nethernet_message;

/**
 * @brief The side of a listener or session that libnethernet calls back into. It is kept by the core until the
 *        runtime is destroyed, so a callback never finds freed memory, whatever became of the PHP object.
 */
typedef struct php_nethernet_link {
    php_nethernet_link_kind kind;        /**< What it is. */
    php_nethernet_core *core;            /**< Its runtime. */
    struct php_nethernet_link *next;     /**< Next link of the core. */
    struct php_nethernet_link *previous; /**< Previous link of the core. */
    zend_object *object; /**< The PHP object, not counted, or NULL once it is gone. */
    bool closed;         /**< libnethernet reported the close. */
    uint32_t holds;      /**< Waits that use the link without an object that owns it. */

    /* Listener. */
    nethernet_listener *listener; /**< Listener, or NULL once closed. */
    bool ready;                   /**< on_ready ran. */
    nethernet_status status;      /**< Status of on_ready. */
    zval announcement;            /**< What the options announced, for announce() to change a part of. */
    zval xbox;                    /**< XboxAccount it listens with, which keeps the account open, or undefined. */
    zval filter;                  /**< Callable that admits joins, or undefined. */
    zend_object **accepted;       /**< Sessions that opened and wait for accept(), each with a reference. */
    size_t accepted_count;        /**< Sessions queued. */
    size_t accepted_capacity;     /**< Room of the queue. */

    /* Session. */
    nethernet_session *session; /**< Session, retained, or NULL before it opens and after the runtime died. */
    struct php_nethernet_link *parent; /**< Listener that admitted it, or NULL for a dial. */
    zend_object *pending; /**< The Session object, with a reference, until it opens or fails. */
    bool open;            /**< on_open ran and on_closed did not. */
    bool writable;        /**< on_writable ran since the last full queue. */
    int close_reason;     /**< Reason of on_closed, a nethernet_close_reason, or -1. */
    int form;             /**< How it was signaled, a nethernet_signaling_form. */
    bool verified;        /**< The player token was verified by the service. */
    zend_string *claims;  /**< Claims of the player, or NULL. */
    zval trust;           /**< Callable that trusts a host key, or undefined. */
    php_nethernet_message *messages; /**< Messages not read yet. */
    size_t message_head;     /**< First unread message. */
    size_t message_count;    /**< Unread messages. */
    size_t message_capacity; /**< Room of the queue. */
    size_t message_bytes;    /**< Bytes of the unread messages. */

    /* Xbox account. */
    nethernet_xbox_account *account; /**< Account, or NULL once closed. */
    bool closing;                    /**< The script closed the account, so nothing starts with it any more. */
    zval profile;                    /**< Profile array once ready, or undefined. */
    zval on_device_code;             /**< Callable told the sign-in code, or undefined. */
    zval on_refresh_token;           /**< Callable told each new refresh token, or undefined. */
    zval on_signed_out;              /**< Callable told that a person has to sign in again, or undefined. */

    /* Operation. */
    zval result; /**< What the operation gathered. */

    php_nethernet_waiter reader; /**< Fiber in accept() or receive(). */
    php_nethernet_waiter writer; /**< Fiber in drain(). */
    php_nethernet_waiter opener; /**< Fiber in listen() or dial(). */
} php_nethernet_link;

/** @brief A PHP object of the extension that wraps a core or a link: its payload, then the engine's object. */
typedef struct php_nethernet_object {
    php_nethernet_core *core; /**< For a Runtime. */
    php_nethernet_link *link; /**< For a Listener, a Session or an XboxAccount. */
    zend_object std;
} php_nethernet_object;

#if defined(ZTS) && defined(COMPILE_DL_NETHERNET)
ZEND_TSRMLS_CACHE_EXTERN()
#endif

/* Classes and enums of the extension. */
extern zend_class_entry *php_nethernet_ce_runtime;
extern zend_class_entry *php_nethernet_ce_listener;
extern zend_class_entry *php_nethernet_ce_session;
extern zend_class_entry *php_nethernet_ce_account;
extern zend_class_entry *php_nethernet_ce_join_request;
extern zend_class_entry *php_nethernet_ce_close_reason;
extern zend_class_entry *php_nethernet_ce_message_channel;
extern zend_class_entry *php_nethernet_ce_signaling_form;
extern zend_class_entry *php_nethernet_ce_log_level;
extern zend_class_entry *php_nethernet_ce_xbox_joinability;
extern zend_class_entry *php_nethernet_ce_xbox_signaling;

/* Methods of Fiber, looked up once: a wait calls two of them. */
extern zend_function *php_nethernet_fiber_start;
extern zend_function *php_nethernet_fiber_suspend;
extern zend_function *php_nethernet_fiber_resume;

/** @brief Number of elements of an array. */
#define PHP_NETHERNET_COUNT(array) (sizeof(array) / sizeof((array)[0]))

/** @brief The engine numbers the cases of an enum from one, in the order they are declared; the C enumerations they
 *         stand for count from zero in the same order. These turn a value into the number of its case and back. */
#define PHP_NETHERNET_CASE_ID(value) ((value) + 1)
#define PHP_NETHERNET_CASE_VALUE(id) ((id) - 1)

/* ---- nethernet.c ---- */

/** @brief Returns the payload of an object of the extension. */
php_nethernet_object *php_nethernet_object_from(zend_object *object);
/** @brief Creates an object of a class of the extension that holds a core or a link. */
zend_object *php_nethernet_object_create(zend_class_entry *ce);
/** @brief Returns the core of a Runtime, or NULL after throwing when the runtime is gone. */
php_nethernet_core *php_nethernet_core_of(zval *self);
/** @brief Returns the link of a Listener, a Session or an XboxAccount, or NULL after throwing when it has none. */
php_nethernet_link *php_nethernet_link_of(zval *self);
/** @brief Returns the case that stands for a value of a C enumeration. The case is not counted for the caller. */
zend_object *php_nethernet_enum_case(zend_class_entry *type, int value);
/** @brief Sets a property of an object that the script gets, also a read-only one. Takes over the value. */
void php_nethernet_property_init(zval *object, const char *name, zval *value);
/** @brief Throws a TransportException for a status of libnethernet. */
void php_nethernet_throw(nethernet_status status);
/** @brief Throws a TransportException with a message of its own, which it takes over; @p close_reason is a
 *         nethernet_close_reason, or -1. */
void php_nethernet_throw_message(nethernet_status status, int close_reason, zend_string *message);
/** @brief Writes an address as text into a new string. */
void php_nethernet_format_address(const nethernet_address *address, zval *out);

/* ---- nethernet_core.c ---- */

/** @brief Returns the time of a clock that only moves forward. */
uint64_t php_nethernet_now_ms(void);
/** @brief Gives a reference to a core back, and frees it with the last one. */
void php_nethernet_core_release(php_nethernet_core *core);
/** @brief Runs one round: the network, the timers, the Fibers that became ready and the logger. Waits up to
 *         @p timeout_ms for something to happen. Returns false with an exception pending. */
bool php_nethernet_core_round(php_nethernet_core *core, uint32_t timeout_ms);
/** @brief Suspends the running Fiber, which a waiter or a timer holds, until the runtime resumes it. Returns false with
 *         an exception pending. */
bool php_nethernet_core_suspend(php_nethernet_core *core);
/** @brief Whether the caller may wait: inside a Fiber and outside every callback. Otherwise throws and returns false.
 *         Methods ask before they start what they would wait for. */
bool php_nethernet_may_wait(void);
/** @brief Suspends the calling Fiber until php_nethernet_wake() on the waiter. Returns false with an exception
 *         pending. */
bool php_nethernet_await(php_nethernet_core *core, php_nethernet_waiter *waiter);
/** @brief Has the Fiber of a waiter, if any, resumed at the end of the round. */
void php_nethernet_wake(php_nethernet_core *core, php_nethernet_waiter *waiter);
/** @brief Releases the Fiber of a waiter without resuming it. */
void php_nethernet_waiter_drop(php_nethernet_waiter *waiter);
/** @brief Tells the collector about the Fiber of a waiter, from the get_gc handler of the object it waits on. */
void php_nethernet_waiter_gc(zend_get_gc_buffer *buffer, const php_nethernet_waiter *waiter);
/** @brief Calls a callable of the script during a round. Nothing may unwind through libnethernet, so an exception
 *         becomes a warning, and exit() and fatal errors take effect when the round ends; until then nothing else is
 *         called. The callable cannot switch Fibers. Returns whether it returned something true. */
bool php_nethernet_call(php_nethernet_core *core, zval *callable, uint32_t count, zval *arguments);
/** @brief The get_gc handler of Runtime. */
HashTable *php_nethernet_runtime_get_gc(zend_object *std, zval **table, int *count);
/** @brief The free_obj handler of Runtime: destroys the runtime. */
void php_nethernet_runtime_free(zend_object *std);

/* ---- nethernet_link.c ---- */

/** @brief Creates a link that belongs to a core. */
php_nethernet_link *php_nethernet_link_create(php_nethernet_core *core, php_nethernet_link_kind kind);
/** @brief Asks libnethernet to close what a link stands for; the close is reported later. */
void php_nethernet_link_close(php_nethernet_link *link);
/** @brief Frees a link that libnethernet reported closed, once no object and no wait uses it. */
void php_nethernet_link_settle(php_nethernet_link *link);
/** @brief Frees a link that no callback can reach any more. */
void php_nethernet_link_free(php_nethernet_link *link);
/** @brief The get_gc handler of Listener, Session and XboxAccount. */
HashTable *php_nethernet_link_get_gc(zend_object *std, zval **table, int *count);
/** @brief The free_obj handler of Listener, Session and XboxAccount: closes what the object stands for. */
void php_nethernet_link_object_free(zend_object *std);

/* ---- nethernet_runtime.c ---- */

ZEND_METHOD(BetterAltay_Nethernet_Runtime, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, spawn);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, run);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, stop);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, poll);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, isActive);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, sleep);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, signInXbox);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, metrics);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, generateIdentityKey);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, identityThumbprint);

/* ---- nethernet_listener.c ---- */

ZEND_METHOD(BetterAltay_Nethernet_Runtime, listen);
ZEND_METHOD(BetterAltay_Nethernet_JoinRequest, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Listener, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Listener, accept);
ZEND_METHOD(BetterAltay_Nethernet_Listener, close);
ZEND_METHOD(BetterAltay_Nethernet_Listener, isClosed);
ZEND_METHOD(BetterAltay_Nethernet_Listener, endpointAddress);
ZEND_METHOD(BetterAltay_Nethernet_Listener, lanAddress);
ZEND_METHOD(BetterAltay_Nethernet_Listener, networkId);
ZEND_METHOD(BetterAltay_Nethernet_Listener, announce);

/* ---- nethernet_dial.c ---- */

ZEND_METHOD(BetterAltay_Nethernet_Runtime, dial);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, dialLan);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, dialXbox);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, scanLan);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, query);

/* ---- nethernet_session.c ---- */

ZEND_METHOD(BetterAltay_Nethernet_Session, __construct);
ZEND_METHOD(BetterAltay_Nethernet_Session, receive);
ZEND_METHOD(BetterAltay_Nethernet_Session, send);
ZEND_METHOD(BetterAltay_Nethernet_Session, drain);
ZEND_METHOD(BetterAltay_Nethernet_Session, close);
ZEND_METHOD(BetterAltay_Nethernet_Session, isOpen);
ZEND_METHOD(BetterAltay_Nethernet_Session, closeReason);
ZEND_METHOD(BetterAltay_Nethernet_Session, form);
ZEND_METHOD(BetterAltay_Nethernet_Session, remoteAddress);
ZEND_METHOD(BetterAltay_Nethernet_Session, networkId);
ZEND_METHOD(BetterAltay_Nethernet_Session, playerClaims);
ZEND_METHOD(BetterAltay_Nethernet_Session, isPlayerVerified);
ZEND_METHOD(BetterAltay_Nethernet_Session, metrics);

/** @brief Creates the link and the pending object of a session that did not open yet; @p parent is the listener that
 *         admitted it, or NULL for a dial. */
php_nethernet_link *php_nethernet_session_link_create(php_nethernet_core *core, php_nethernet_link *parent);
/** @brief Returns the callbacks of a session that report to a link. */
nethernet_session_events php_nethernet_session_events_for(php_nethernet_link *link);

/* ---- nethernet_options.c ---- */

/** @brief Most elements of "publicAddresses" and "stunServers", as many as libnethernet takes. */
#define PHP_NETHERNET_LIST_LIMIT 4U

/** @brief Space for the options an array is inside of. */
#define PHP_NETHERNET_PATH_MAX 64U

/** @brief Where an options array is, for the messages of its errors. */
typedef struct php_nethernet_option_place {
    uint32_t argument;                 /**< Number of the argument that holds it. */
    char path[PHP_NETHERNET_PATH_MAX]; /**< Options it is inside of: "", or "turnServers.0.". */
} php_nethernet_option_place;

typedef struct php_nethernet_option php_nethernet_option;

/** @brief Checks the value of an option, which is not NULL, and writes it to @p field. Returns false after throwing.
 *         What a field points to belongs to the options array. */
typedef bool (*php_nethernet_option_reader)(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                            const zval *value, void *field);

/** @brief A key an options array may have. */
struct php_nethernet_option {
    const char *name;                 /**< Key. */
    php_nethernet_option_reader read; /**< Reader of its type; the comment of each says what the field must be. */
    size_t offset;                    /**< Offset of the field in the structure of its group. */
    zend_long minimum;                /**< Least value of an integer. */
    zend_long maximum;                /**< Greatest value of an integer. */
};

/** @brief Options that write to the same structure. */
typedef struct php_nethernet_option_group {
    const php_nethernet_option *options; /**< Table. */
    size_t count;                        /**< Options in the table. */
    void *base;                          /**< Structure their offsets count from. */
} php_nethernet_option_group;

/** @brief Up to PHP_NETHERNET_LIST_LIMIT addresses. */
typedef struct php_nethernet_address_list {
    nethernet_address addresses[PHP_NETHERNET_LIST_LIMIT]; /**< Addresses. */
    size_t count;                                          /**< Addresses in use. */
} php_nethernet_address_list;

/** @brief Up to PHP_NETHERNET_LIST_LIMIT strings. */
typedef struct php_nethernet_text_list {
    const char *texts[PHP_NETHERNET_LIST_LIMIT]; /**< Strings. */
    size_t count;                                /**< Strings in use. */
} php_nethernet_text_list;

/** @brief Up to NETHERNET_TURN_SERVER_LIMIT TURN servers. */
typedef struct php_nethernet_turn_list {
    nethernet_turn_server servers[NETHERNET_TURN_SERVER_LIMIT]; /**< Servers. */
    size_t count;                                               /**< Servers in use. */
} php_nethernet_turn_list;

/** @brief Reads an options array. Every key must be in one of the groups; what the array leaves out, or has as NULL,
 *         leaves its field alone. Returns false after throwing. Accepts a NULL array. */
bool php_nethernet_options_read(const HashTable *given, uint32_t argument, const php_nethernet_option_group *groups,
                                size_t group_count);
/** @brief Reads the value of an option that is an options array itself, for the readers of such options. */
bool php_nethernet_option_nested(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                 const zval *value, const php_nethernet_option *options, size_t count, void *base);

/** @brief Throws for an option whose value has the wrong type. Returns false, for the reader to return. */
bool php_nethernet_option_type_error(const php_nethernet_option *option, const php_nethernet_option_place *place,
                                     const char *expected, const zval *value);

/* The readers. Those of integers check the range of the option; the other types have none. */
#define PHP_NETHERNET_READER(name)                                                                                     \
    bool php_nethernet_read_##name(const php_nethernet_option *option, const php_nethernet_option_place *place,        \
                                   const zval *value, void *field)

/** @brief Integer into a uint32_t. */
PHP_NETHERNET_READER(uint32);
/** @brief Integer into an int32_t. */
PHP_NETHERNET_READER(int32);
/** @brief Boolean into a bool. */
PHP_NETHERNET_READER(bool);
/** @brief String into a const char *. */
PHP_NETHERNET_READER(text);
/** @brief Address into a nethernet_address. */
PHP_NETHERNET_READER(address);
/** @brief Key of generateIdentityKey() into a const uint8_t *. */
PHP_NETHERNET_READER(identity_key);
/** @brief Callable into a const zval *. */
PHP_NETHERNET_READER(callable);
/** @brief Numeric network ID, a decimal string or an integer, into a uint64_t. */
PHP_NETHERNET_READER(network_id);
/** @brief XboxJoinability into a nethernet_xbox_joinability. */
PHP_NETHERNET_READER(xbox_joinability);
/** @brief XboxSignaling into a nethernet_xbox_signaling_protocol. */
PHP_NETHERNET_READER(xbox_signaling);
/** @brief List of addresses into a php_nethernet_address_list. */
PHP_NETHERNET_READER(address_list);
/** @brief List of strings into a php_nethernet_text_list. */
PHP_NETHERNET_READER(text_list);
/** @brief List of TURN servers into a php_nethernet_turn_list. */
PHP_NETHERNET_READER(turn_servers);
/** @brief Array of limits into a nethernet_session_limits. */
PHP_NETHERNET_READER(limits);

/** @brief Reads a numeric network ID in decimal digits. Returns false when it is anything else. */
bool php_nethernet_parse_network_id(const zend_string *text, uint64_t *out);
/** @brief Returns the group of the options that make an announcement. */
php_nethernet_option_group php_nethernet_announcement_group(nethernet_announcement *out);
/** @brief Copies the options that make an announcement into a new array. */
void php_nethernet_announcement_pick(const HashTable *given, zval *out);

/* ---- nethernet_xbox.c ---- */

zend_result php_nethernet_xbox_minit(void);
/** @brief Signs an account in and returns its XboxAccount in @p return_value, or throws. */
void php_nethernet_xbox_account_create(php_nethernet_core *core, const HashTable *options, zval *return_value);
/** @brief Returns the account of an XboxAccount object, or NULL after throwing when it is closed. */
nethernet_xbox_account *php_nethernet_account_of(const zval *object);

/* ---- nethernet_watch.c ---- */

ZEND_METHOD(BetterAltay_Nethernet_Runtime, watch);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, setWatchInterest);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, cancelWatch);
ZEND_METHOD(BetterAltay_Nethernet_Runtime, wake);

/** @brief Moves the watches that became ready in the round into an array of identifier to conditions. */
void php_nethernet_watches_take(php_nethernet_core *core, zval *out);
/** @brief Stops the watches whose stream the script closed. The number of a closed descriptor goes to the next one that
 *         is opened, so this runs before libnethernet may open any. */
void php_nethernet_watches_sweep(php_nethernet_core *core);
/** @brief Destroys every watch of a runtime that is going away. */
void php_nethernet_watches_shutdown(php_nethernet_core *core);

/* ---- nethernet_log.c ---- */

/** @brief Makes a logger that keeps the records of a level or above for a callable. */
php_nethernet_log *php_nethernet_log_create(zval *callable, nethernet_log_level level);
/** @brief Returns what libnethernet writes to. */
nethernet_log_logger *php_nethernet_log_destination(php_nethernet_log *log);
/** @brief Gives the waiting records to the callable of a runtime. */
void php_nethernet_log_deliver(php_nethernet_core *core);
/** @brief Tells the collector about the callable, from the get_gc handler of the runtime. */
void php_nethernet_log_gc(zend_get_gc_buffer *buffer, const php_nethernet_log *log);
/** @brief Drops the waiting records and frees the logger. Accepts NULL. */
void php_nethernet_log_free(php_nethernet_log *log);

#endif /* PHP_NETHERNET_H */
