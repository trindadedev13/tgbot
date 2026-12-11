#include "tgbot.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "cJSON.h"
#include <curl/curl.h>

bool
init_telegram_api (struct telegram_api_t *api, const char *token)
{
    if (!api || !token)
        return false;

    if (!(api->curl = curl_easy_init ()))
        return false;

    if (!(api->token = strdup (token)))
    {
        curl_easy_cleanup (api->curl);
        return false;
    }

    return true;
}

bool
deinit_telegram_api (struct telegram_api_t *api)
{
    if (!api || !api->token || !api->curl)
        return false;

    curl_easy_cleanup (api->curl);
    free (api->token);
    api->curl = NULL;
    api->token = NULL;
    return true;
}

struct buffer_t
{
    char *data;
    size_t size;
};

static size_t
_write_callback (void *contents, size_t size, size_t nmemb, void *udata)
{
    size_t total = size * nmemb;
    struct buffer_t *buf = udata;
    char *data = realloc (buf->data, buf->size + total + 1);
    if (!data)
        return 0;
    buf->data = data;
    memcpy (buf->data + buf->size, contents, total);
    buf->size += total;
    buf->data[buf->size] = '\0';
    return total;
}

bool
get_telegram_url_for (char *dest, size_t dest_size, const char *token,
                      const char *endpoint)
{
    if (!dest || dest_size == 0 || !token || !endpoint)
        return false;

    if (snprintf (dest, dest_size, TELEGRAM_BASE_URL "/bot%s%s", token,
                  endpoint)
        < 0)
        return false;
    return true;
}

struct cJSON *
tg_request (struct telegram_api_t *api, const char *endpoint,
            struct cJSON const *params)
{
    if (!api || !api->token || !api->curl)
        return NULL;

    char url[256] = { 0 };
    if (!get_telegram_url_for (url, sizeof url, api->token, endpoint))
        return NULL;

    if (!cJSON_IsObject (params))
        return NULL;

    char *body = NULL;
    size_t body_size = 0;
    struct cJSON *item = NULL;
    cJSON_ArrayForEach (item, params)
    {
        char *key = curl_easy_escape (api->curl, item->string, 0);
        char *value = NULL;
        if (!key)
            goto err;
        if (cJSON_IsString (item))
        {
            value = curl_easy_escape (api->curl, item->valuestring, 0);
        }
        else
        {
            char *raw = cJSON_PrintUnformatted (item);
            if (raw)
            {
                value = curl_easy_escape (api->curl, raw, 0);
                cJSON_free (raw);
            }
        }

        if (!value)
        {
            curl_free (key);
            goto err;
        }

        size_t len = strlen (key) + strlen (value) + 2;
        char *newbody = realloc (body, body_size + len + 1);
        if (!newbody)
        {
            curl_free (key);
            curl_free (value);
            goto err;
        }
        body = newbody;
        snprintf (body + body_size, len + 1, "%s%s=%s", body_size ? "&" : "",
                  key, value);
        body_size += strlen (body + body_size);
        curl_free (key);
        curl_free (value);
    }

    struct buffer_t response = { 0 };

    curl_easy_reset (api->curl);
    curl_easy_setopt (api->curl, CURLOPT_URL, url);
    curl_easy_setopt (api->curl, CURLOPT_POST, 1L);
    curl_easy_setopt (api->curl, CURLOPT_POSTFIELDS, body ? body : "");
    curl_easy_setopt (api->curl, CURLOPT_POSTFIELDSIZE_LARGE,
                      (curl_off_t)body_size);
    curl_easy_setopt (api->curl, CURLOPT_WRITEFUNCTION, _write_callback);
    curl_easy_setopt (api->curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt (api->curl, CURLOPT_TIMEOUT, 70L);

    CURLcode result = curl_easy_perform (api->curl);
    if (result != CURLE_OK)
        goto err;

    long status_code = 0;
    curl_easy_getinfo (api->curl, CURLINFO_RESPONSE_CODE, &status_code);
    if (status_code != 200)
        goto err;

    struct cJSON *json = cJSON_Parse (response.data ? response.data : "");
    if (!json)
        goto err;

    struct cJSON *ok = cJSON_GetObjectItemCaseSensitive (json, "ok");
    if (!cJSON_IsTrue (ok))
    {
        struct cJSON *desc
            = cJSON_GetObjectItemCaseSensitive (json, "description");
        fprintf (stderr, "Telegram API Error: %s\n",
                 (cJSON_IsString (desc)) ? desc->valuestring : "Unk err");
        goto err;
    }

    struct cJSON *result_item
        = cJSON_DetachItemFromObjectCaseSensitive (json, "result");
err:
    if (json)
        cJSON_Delete (json);
    if (body)
        free (body);
    if (response.data)
        free (response.data);
    return result_item;
}

struct cJSON *
tg_get_updates_raw (struct telegram_api_t *api, int64_t offset, int timeout)
{
    struct cJSON *params = cJSON_CreateObject ();
    if (!params)
        return NULL;

    cJSON_AddNumberToObject (params, "offset", offset);
    cJSON_AddNumberToObject (params, "timeout", timeout);

    struct cJSON *allowed_updates
        = cJSON_AddArrayToObject (params, "allowed_updates");
    if (!allowed_updates)
    {
        cJSON_Delete (params);
        return NULL;
    }

    cJSON_AddItemToArray (allowed_updates, cJSON_CreateString ("message"));

    struct cJSON *result = tg_request (api, "/getUpdates", params);
    cJSON_Delete (params);
    return result;
}

struct cJSON *
tg_send_message_raw (struct telegram_api_t *api, const char *text,
                     int64_t chat_id, int64_t reply_id)
{
    if (!api || !text || chat_id == 0)
        return NULL;

    struct cJSON *result = NULL;
    struct cJSON *params = cJSON_CreateObject ();
    if (!params)
        return NULL;

    cJSON_AddStringToObject (params, "text", text);
    cJSON_AddNumberToObject (params, "chat_id", chat_id);

    // no reply message, just send plain
    if (reply_id == 0)
        goto end;

    // add message_id to reply_paramethers
    struct cJSON *reply_params
        = cJSON_AddObjectToObject (params, "reply_parameters");
    if (!reply_params)
    {
        cJSON_Delete (params);
        return NULL;
    }

    cJSON_AddNumberToObject (reply_params, "message_id", reply_id);

end:
    result = tg_request (api, "/sendMessage", params);
    cJSON_Delete (params);
    return result;
}

// TODO: Add cleanup function
bool
tg_parse_user (struct telegram_user_t *user, struct cJSON *user_item)
{
    if (!user || !user_item)
        return false;

    struct cJSON *usr_id_item
        = cJSON_GetObjectItemCaseSensitive (user_item, "id");
    if (!usr_id_item)
        return false;
    user->id = cJSON_GetNumberValue (usr_id_item);

    struct cJSON *usr_name_item
        = cJSON_GetObjectItemCaseSensitive (user_item, "username");
    if (usr_name_item)
        user->username = cJSON_GetStringValue (usr_name_item);

    struct cJSON *usr_firstname_item
        = cJSON_GetObjectItemCaseSensitive (user_item, "first_name");
    if (usr_firstname_item)
        user->first_name = cJSON_GetStringValue (usr_firstname_item);

    struct cJSON *usr_lastname_item
        = cJSON_GetObjectItemCaseSensitive (user_item, "last_name");
    if (usr_lastname_item)
        user->last_name = cJSON_GetStringValue (usr_lastname_item);

    return true;
}

// TODO: Add cleanup function
bool
tg_parse_message (struct telegram_message_t *message,
                  struct cJSON *message_item)
{
    if (!message || !message_item)
        return false;

    message->data = message_item;

    struct cJSON *msg_id_item
        = cJSON_GetObjectItemCaseSensitive (message_item, "message_id");
    if (!msg_id_item)
        return false;
    message->id = cJSON_GetNumberValue (msg_id_item);

    // message.chat
    struct cJSON *msg_chat_item
        = cJSON_GetObjectItemCaseSensitive (message_item, "chat");
    if (!msg_chat_item)
        return false;

    // chat.id
    struct cJSON *msg_chat_id_item
        = cJSON_GetObjectItemCaseSensitive (msg_chat_item, "id");
    if (!msg_chat_id_item)
        return false;
    message->chat_id = cJSON_GetNumberValue (msg_chat_id_item);

    // here we have the entire message replied
    struct cJSON *msg_reply_to_item
        = cJSON_GetObjectItemCaseSensitive (message_item, "reply_to_message");
    if (msg_reply_to_item)
    {
        message->reply_to = malloc (sizeof *message->reply_to);
        if (!tg_parse_message (message->reply_to, msg_reply_to_item))
        {
            // TODO: cleanup func
            free (message->reply_to);
            message->reply_to = NULL;
        }
    }

    struct cJSON *msg_text_item
        = cJSON_GetObjectItemCaseSensitive (message_item, "text");
    if (msg_text_item)
    {
        // idk if i need to free it
        message->text = cJSON_GetStringValue (msg_text_item);
    }

    struct cJSON *msg_from_item
        = cJSON_GetObjectItemCaseSensitive (message_item, "from");
    if (msg_from_item)
    {
        message->from = malloc (sizeof *message->from);
        if (!tg_parse_user (message->from, msg_from_item))
        {
            // TODO: cleanup func
            free (message->from);
            message->from = NULL;
        }
    }

    return true;
}

// TODO: Add cleanup function
bool
tg_parse_update (struct telegram_update_t *update, struct cJSON *update_item)
{
    if (!update || !update_item)
        return false;

    update->data = update_item;
    update->message = NULL;

    struct cJSON *upd_id_item
        = cJSON_GetObjectItemCaseSensitive (update_item, "update_id");
    update->id = cJSON_GetNumberValue (upd_id_item);

    struct cJSON *upd_message_item
        = cJSON_GetObjectItemCaseSensitive (update_item, "message");
    if (upd_message_item)
    {
        update->message = malloc (sizeof *update->message);
        if (!tg_parse_message (update->message, upd_message_item))
            free (update->message);
    }
    return true;
}
