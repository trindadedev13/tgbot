#ifndef TELEGRAM_BOT_H
#define TELEGRAM_BOT_H

#include <stdbool.h>
#include <stdint.h>

#include <curl/curl.h>

#define TELEGRAM_BASE_URL "https://api.telegram.org"

/**
 * Below there's the types used in the API.
 * Notes:
 *  _Nullable fields are optional, so they may be NULL, or not, LOL.
 */

/**
 * Represents an instance of the API
 * You MUST use it with
 *   @init_telegram_api and @deinit_telegram_api
 */
struct telegram_api_t
{
    // both are initialized by @init_telegram_api

    CURL *_Nonnull curl;
    char *_Nonnull token;
};

/** Represents User object from Telegram API */
struct telegram_user_t
{
    struct cJSON *_Nonnull data;

    int64_t id;

    char *_Nullable username;
    char *_Nullable first_name;
    char *_Nullable last_name;
};

/** Represents Message object from Telegram API */
struct telegram_message_t
{
    struct cJSON *_Nonnull data;
    int64_t id;
    int64_t chat_id;

    char *_Nullable text;
    struct telegram_message_t *_Nullable reply_to;
    struct telegram_user_t *_Nullable from;
};

/** Represents Update object from Telegram API */
struct telegram_update_t
{
    struct cJSON *_Nonnull data;
    int64_t id;

    struct telegram_message_t *_Nullable message;
};

/**
 * Initializes the Telegram API stuff.
 *
 * initializes Curl and stores a copy of bot_token
 *
 * @api:   instance to be initialized
 * @token: your bot token
 */
bool init_telegram_api (struct telegram_api_t *_Nonnull api,
                        const char *_Nonnull token);

/**
 * Cleanup telegram api stuff
 *
 * Cleanup curl and free the token.
 *
 * @api: instance to be cleaned up
 */
bool deinit_telegram_api (struct telegram_api_t *_Nonnull api);

/**
 * Returns the full telegram bot api URL.
 *
 * @dest:      where to store the URL.
 * @dest_size: size of @dest.
 * @token:     your bot token
 * @endpoint   the method you wanna call, i.e: "/getUpdates".
 */
bool get_telegram_url_for (char *_Nonnull dest, size_t dest_size,
                           const char *_Nonnull token,
                           const char *_Nonnull endpoint);

/**
 * Telegram API base Request function.
 * it's the boilerplate for making any request to telegram bot api.
 *
 * @api:      current telegram api instance.
 * @endpoint: which method from api you want call, i.e: "/getUpdates"
 * @params:   the params for that method
 */
struct cJSON *_Nullable tg_request (struct telegram_api_t *_Nonnull api,
                                    const char *_Nonnull endpoint,
                                    struct cJSON const *_Nonnull params);

/**
 * Get's the updates from your bot
 * NOTE: for now, it only supports message updates
 *
 * @api:     current telegram api instance
 * @offset:  id of the first update to be returned.
 * @timeout: timeout in seconds for long polling
 */
struct cJSON *_Nullable tg_get_updates_raw (
    struct telegram_api_t *_Nonnull api, int64_t offset, int timeout);

/** Send's a message as bot
 *
 * @api:      current telegram api instance
 * @text:     message content
 * @chat_id:  chat where it should be sent
 * @reply_id: message id to be replied (if you don't want reply, set it to 0)
 */
struct cJSON *_Nullable tg_send_message_raw (
    struct telegram_api_t *_Nonnull api, const char *_Nonnull text,
    int64_t chat_id, int64_t reply_id);

/**
 * Parses the user structure from Telegram API
 *
 * @user       : the dest, where the parsing result will be placed.
 * @user_item: : raw json to be parsed.
 */
// TODO: Add cleanup function
bool tg_parse_user (struct telegram_user_t *_Nonnull user,
                    struct cJSON *_Nonnull user_item);

/**
 * Parses the message structure from Telegram API Response.
 *
 * @message:      the dest, where the parsing result will be placed.
 * @message_item: raw json to be parsed.
 */
// TODO: Add cleanup function
bool tg_parse_message (struct telegram_message_t *_Nonnull message,
                       struct cJSON *_Nonnull message_item);

/**
 * Parses the update structure from Telegram API Response.
 *
 * @update:      the dest, where the parsing result will be placed.
 * @update_item: raw json to be parsed.
 */
// TODO: Add cleanup function
bool tg_parse_update (struct telegram_update_t *_Nonnull update,
                      struct cJSON *_Nonnull update_item);

#endif
