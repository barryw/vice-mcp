/*
 * mcp_tools_input.c - MCP keyboard and joystick tool handlers
 *
 * Written by:
 *  Barry Walker <barrywalker@gmail.com>
 *
 * This file is part of VICE, the Versatile Commodore Emulator.
 * See README for copyright notice.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA
 *  02111-1307  USA.
 *
 */

#include "mcp_tools_internal.h"

#include "arch/shared/hotkeys/vhkkeysyms.h"
#include "charset.h"
#include "interrupt.h"   /* For interrupt_maincpu_trigger_trap */
#include "joyport/joyport.h"
#include "joyport/joystick.h"
#include "kbdbuf.h"
#include "keyboard.h"
#include "machine.h"
#include "resources.h"
#include "vsync.h"

/* Forward declarations for keyboard auto-release functions (defined later with matrix code) */
static void mcp_keyboard_vsync_callback(void *unused);
static void mcp_keyboard_frame_trap(uint16_t addr, void *data);
static void mcp_keyboard_schedule_vsync_check(void);
static int add_pending_vhk_key_release(signed long key_code, int modifiers, int frames);
static int add_pending_joystick_center(unsigned int port, int frames);
static int free_key_release_slots(void);
static int free_vhk_release_slots(void);

#define NO_RELEASE_SLOT_MESSAGE \
    "No free auto-release slot (16 releases pending); retry after some keys are released"

/* =============================================================================
 * Phase 3.1: Input Control
 * =============================================================================
 */

cJSON* mcp_tool_keyboard_type(cJSON *params)
{
    cJSON *response;
    cJSON *text_item, *petscii_upper_item;
    const char *text;
    char *converted_text = NULL;
    int result;
    int petscii_upper = 1;  /* Default: convert for uppercase PETSCII mode */

    log_message(mcp_tools_log, "Keyboard type request");

    /* Get required text parameter */
    text_item = cJSON_GetObjectItem(params, "text");
    if (text_item == NULL || !cJSON_IsString(text_item)) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing or invalid 'text' parameter");
    }

    text = text_item->valuestring;
    if (text == NULL || text[0] == '\0') {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Text parameter cannot be empty");
    }

    /* Check optional petscii_upper parameter (default true)
     * When true (default): Convert uppercase ASCII to unshifted PETSCII (0x41-0x5A)
     *   so they display as uppercase A-Z in the C64's default uppercase mode.
     *   This is the intuitive behavior: "LOAD" displays as "LOAD".
     * When false: Use raw PETSCII conversion where uppercase ASCII maps to
     *   shifted PETSCII (0xC1-0xDA) which displays as graphics in uppercase mode.
     */
    petscii_upper_item = cJSON_GetObjectItem(params, "petscii_upper");
    if (petscii_upper_item != NULL) {
        if (cJSON_IsBool(petscii_upper_item)) {
            petscii_upper = cJSON_IsTrue(petscii_upper_item);
        } else if (cJSON_IsNumber(petscii_upper_item)) {
            petscii_upper = (petscii_upper_item->valueint != 0);
        }
    }

    log_message(mcp_tools_log, "Typing text: %s (petscii_upper=%d)", text, petscii_upper);

    /* If petscii_upper is enabled, convert uppercase ASCII to lowercase
     * so that VICE's PETSCII conversion produces unshifted codes (0x41-0x5A)
     * which display as uppercase in the C64's default character set mode */
    if (petscii_upper) {
        size_t len = strlen(text);
        size_t i;
        converted_text = lib_malloc(len + 1);
        if (converted_text == NULL) {
            return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
        }
        for (i = 0; i < len; i++) {
            char c = text[i];
            /* Convert uppercase ASCII to lowercase for correct PETSCII display */
            if (c >= 'A' && c <= 'Z') {
                converted_text[i] = c + ('a' - 'A');  /* Convert to lowercase */
            } else {
                converted_text[i] = c;
            }
        }
        converted_text[len] = '\0';
        text = converted_text;
    }

    /* Feed text to keyboard buffer
     * Note: kbdbuf_feed_string returns 0 on success, -1 on failure
     * (queue full or keyboard buffer disabled) */
    result = kbdbuf_feed_string(text);

    if (converted_text != NULL) {
        lib_free(converted_text);
    }

    if (result < 0) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Failed to queue keyboard input (buffer full or disabled)");
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "characters_queued", (int)strlen(text_item->valuestring));

    return response;
}

cJSON* mcp_tool_keyboard_petscii(cJSON *params)
{
    cJSON *response;
    cJSON *data_item;
    char *bytes;
    int i;
    int count;
    int result;

    log_message(mcp_tools_log, "Keyboard PETSCII feed request");

    if (params == NULL) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing parameters");
    }

    data_item = cJSON_GetObjectItem(params, "data");
    if (data_item == NULL || !cJSON_IsArray(data_item)) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing or invalid 'data' parameter");
    }

    count = cJSON_GetArraySize(data_item);
    if (count < 1 || count > 4096) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "data length must be 1-4096 bytes");
    }

    bytes = lib_malloc((size_t)count + 1);
    if (bytes == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    for (i = 0; i < count; i++) {
        cJSON *value_item = cJSON_GetArrayItem(data_item, i);
        int value;

        if (value_item == NULL || !cJSON_IsNumber(value_item)) {
            lib_free(bytes);
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "data must contain only numbers");
        }

        value = value_item->valueint;
        if (value <= 0 || value > 255) {
            lib_free(bytes);
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "PETSCII byte values must be 1-255");
        }
        bytes[i] = (char)(value & 0xff);
    }
    bytes[count] = '\0';

    result = kbdbuf_feed(bytes);
    lib_free(bytes);

    if (result < 0) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Failed to queue PETSCII input (buffer full or disabled)");
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "bytes_queued", count);

    return response;
}

/* Parse a key name or code from JSON to a VHK key code.
 *
 * @param key_item  JSON item containing key name (string) or code (number)
 * @param key_code  Output: the parsed key code
 * @return 0 on success, -1 if key_item is NULL, -2 if key name is unknown,
 *         -3 if key_item is neither string nor number
 */
static int parse_key_code(cJSON *key_item, signed long *key_code)
{
    const char *key_name;

    if (key_item == NULL) {
        return -1;
    }

    if (cJSON_IsString(key_item)) {
        key_name = key_item->valuestring;

        /* Map common key names to VHK codes */
        if (strcmp(key_name, "Return") == 0 || strcmp(key_name, "Enter") == 0) {
            *key_code = VHK_KEY_Return;
        } else if (strcmp(key_name, "Space") == 0) {
            *key_code = ' ';
        } else if (strcmp(key_name, "BackSpace") == 0) {
            *key_code = VHK_KEY_BackSpace;
        } else if (strcmp(key_name, "Delete") == 0) {
            *key_code = VHK_KEY_Delete;
        } else if (strcmp(key_name, "Escape") == 0) {
            *key_code = VHK_KEY_Escape;
        } else if (strcmp(key_name, "Tab") == 0) {
            *key_code = VHK_KEY_Tab;
        } else if (strcmp(key_name, "Up") == 0) {
            *key_code = VHK_KEY_Up;
        } else if (strcmp(key_name, "Down") == 0) {
            *key_code = VHK_KEY_Down;
        } else if (strcmp(key_name, "Left") == 0) {
            *key_code = VHK_KEY_Left;
        } else if (strcmp(key_name, "Right") == 0) {
            *key_code = VHK_KEY_Right;
        } else if (strcmp(key_name, "Home") == 0) {
            *key_code = VHK_KEY_Home;
        } else if (strcmp(key_name, "End") == 0) {
            *key_code = VHK_KEY_End;
        } else if (strcmp(key_name, "F1") == 0) {
            *key_code = VHK_KEY_F1;
        } else if (strcmp(key_name, "F2") == 0) {
            *key_code = VHK_KEY_F2;
        } else if (strcmp(key_name, "F3") == 0) {
            *key_code = VHK_KEY_F3;
        } else if (strcmp(key_name, "F4") == 0) {
            *key_code = VHK_KEY_F4;
        } else if (strcmp(key_name, "F5") == 0) {
            *key_code = VHK_KEY_F5;
        } else if (strcmp(key_name, "F6") == 0) {
            *key_code = VHK_KEY_F6;
        } else if (strcmp(key_name, "F7") == 0) {
            *key_code = VHK_KEY_F7;
        } else if (strcmp(key_name, "F8") == 0) {
            *key_code = VHK_KEY_F8;
        } else if (strlen(key_name) == 1) {
            /* Single character - use ASCII value */
            *key_code = (signed long)key_name[0];
        } else {
            return -2;  /* Unknown key name */
        }
    } else if (cJSON_IsNumber(key_item)) {
        *key_code = (signed long)key_item->valueint;
    } else {
        return -3;  /* Invalid type */
    }

    return 0;
}

/* Parse keyboard modifiers from a JSON array.
 *
 * @param mod_item  JSON array of modifier strings (may be NULL)
 * @return Combined modifier bitmask (VHK_MOD_*)
 */
static int parse_key_modifiers(cJSON *mod_item)
{
    int modifiers = 0;
    int i;

    if (mod_item == NULL || !cJSON_IsArray(mod_item)) {
        return 0;
    }

    for (i = 0; i < cJSON_GetArraySize(mod_item); i++) {
        cJSON *mod = cJSON_GetArrayItem(mod_item, i);
        if (cJSON_IsString(mod)) {
            const char *mod_name = mod->valuestring;
            if (strcmp(mod_name, "shift") == 0) {
                modifiers |= VHK_MOD_SHIFT;
            } else if (strcmp(mod_name, "control") == 0 || strcmp(mod_name, "ctrl") == 0) {
                modifiers |= VHK_MOD_CONTROL;
            } else if (strcmp(mod_name, "alt") == 0) {
                modifiers |= VHK_MOD_ALT;
            } else if (strcmp(mod_name, "meta") == 0) {
                modifiers |= VHK_MOD_META;
            } else if (strcmp(mod_name, "command") == 0 || strcmp(mod_name, "cmd") == 0) {
                modifiers |= VHK_MOD_COMMAND;
            }
        }
    }

    return modifiers;
}

cJSON* mcp_tool_keyboard_key_press(cJSON *params)
{
    cJSON *response;
    cJSON *key_item, *hold_frames_item, *hold_ms_item;
    signed long key_code = 0;
    int modifiers = 0;
    int hold_frames = 0;
    int hold_ms = 0;
    int result;

    log_message(mcp_tools_log, "Keyboard key press request");

    /* Get required key parameter */
    key_item = cJSON_GetObjectItem(params, "key");
    result = parse_key_code(key_item, &key_code);
    if (result == -1) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing 'key' parameter");
    } else if (result == -2) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Unknown key name");
    } else if (result == -3) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "'key' must be string or number");
    }

    /* Get optional modifiers */
    modifiers = parse_key_modifiers(cJSON_GetObjectItem(params, "modifiers"));

    /* Get hold duration parameters */
    hold_frames_item = cJSON_GetObjectItem(params, "hold_frames");
    hold_ms_item = cJSON_GetObjectItem(params, "hold_ms");

    if (hold_frames_item != NULL && cJSON_IsNumber(hold_frames_item)) {
        hold_frames = hold_frames_item->valueint;
        if (hold_frames < 1 || hold_frames > 300) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "hold_frames must be 1-300");
        }
    }

    if (hold_ms_item != NULL && cJSON_IsNumber(hold_ms_item)) {
        hold_ms = hold_ms_item->valueint;
        if (hold_ms < 1 || hold_ms > 5000) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "hold_ms must be 1-5000");
        }
        /* Convert ms to frames: 50fps (PAL) = 20ms/frame, round up, minimum 1 */
        hold_frames = (hold_ms + 19) / 20;
        if (hold_frames < 1) hold_frames = 1;
    }

    if (hold_frames > 0 && free_vhk_release_slots() == 0) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, NO_RELEASE_SLOT_MESSAGE);
    }

    log_message(mcp_tools_log, "Pressing key: code=%ld, modifiers=0x%04x", key_code, (unsigned int)modifiers);

    /* Press the key */
    keyboard_key_pressed(key_code, modifiers);

    /* Schedule auto-release if hold duration specified (a slot is free) */
    if (hold_frames > 0) {
        add_pending_vhk_key_release(key_code, modifiers, hold_frames);
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "key_code", key_code);
    cJSON_AddNumberToObject(response, "modifiers", modifiers);

    /* Report scheduled auto-release if applicable */
    if (hold_frames > 0) {
        cJSON_AddNumberToObject(response, "hold_frames", hold_frames);
        if (hold_ms > 0) {
            cJSON_AddNumberToObject(response, "hold_ms", hold_ms);
        }
        cJSON_AddBoolToObject(response, "auto_release_scheduled", 1);
    }

    return response;
}

cJSON* mcp_tool_keyboard_key_release(cJSON *params)
{
    cJSON *response;
    cJSON *key_item;
    signed long key_code = 0;
    int modifiers = 0;
    int result;

    log_message(mcp_tools_log, "Keyboard key release request");

    /* Get required key parameter */
    key_item = cJSON_GetObjectItem(params, "key");
    result = parse_key_code(key_item, &key_code);
    if (result == -1) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing 'key' parameter");
    } else if (result == -2) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Unknown key name");
    } else if (result == -3) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "'key' must be string or number");
    }

    /* Get optional modifiers */
    modifiers = parse_key_modifiers(cJSON_GetObjectItem(params, "modifiers"));

    log_message(mcp_tools_log, "Releasing key: code=%ld, modifiers=0x%04x", key_code, (unsigned int)modifiers);

    /* Release the key */
    keyboard_key_released(key_code, modifiers);

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "key_code", key_code);
    cJSON_AddNumberToObject(response, "modifiers", modifiers);

    return response;
}

/* Press or release the RESTORE key.
 *
 * RESTORE is special - it's not in the keyboard matrix but directly triggers
 * an NMI (Non-Maskable Interrupt). This is used for:
 * - RUN/STOP + RESTORE: Soft reset (returns to READY prompt)
 * - RESTORE alone: Triggers NMI handler
 *
 * Parameters:
 *   pressed: boolean - true to press, false to release (default: true)
 *
 * For RUN/STOP + RESTORE combination:
 *   1. Press RUN/STOP via keyboard.matrix (row 7, col 7)
 *   2. Press RESTORE via this tool
 *   3. Release both
 */
cJSON* mcp_tool_keyboard_restore(cJSON *params)
{
    cJSON *response;
    cJSON *pressed_item;
    int pressed = 1;  /* Default: press */

    log_message(mcp_tools_log, "RESTORE key request");

    /* Get optional pressed parameter */
    if (params != NULL) {
        pressed_item = cJSON_GetObjectItem(params, "pressed");
        if (pressed_item != NULL && cJSON_IsBool(pressed_item)) {
            pressed = cJSON_IsTrue(pressed_item);
        }
    }

    log_message(mcp_tools_log, "RESTORE key %s", pressed ? "pressed" : "released");

    /* Trigger RESTORE via machine API - this triggers NMI */
    machine_set_restore_key(pressed ? 1 : 0);

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddBoolToObject(response, "pressed", pressed);
    cJSON_AddStringToObject(response, "message", pressed ? "RESTORE pressed (NMI triggered)" : "RESTORE released");

    return response;
}

static int parse_joystick_value(cJSON *params, unsigned int *port, uint16_t *value, const char **error_msg)
{
    cJSON *port_item, *dir_item, *fire_item;
    unsigned int parsed_port = 1;  /* Default to port 1 */
    uint16_t parsed_value = 0;

    /* Get optional port parameter (1 or 2) */
    port_item = params ? cJSON_GetObjectItem(params, "port") : NULL;
    if (port_item != NULL && cJSON_IsNumber(port_item)) {
        parsed_port = (unsigned int)port_item->valueint;
        if (parsed_port < 1 || parsed_port > 2) {
            *error_msg = "Port must be 1 or 2";
            return -1;
        }
    }

    /* Get optional direction parameter (string or array) */
    dir_item = params ? cJSON_GetObjectItem(params, "direction") : NULL;
    if (dir_item != NULL) {
        if (cJSON_IsString(dir_item)) {
            const char *dir = dir_item->valuestring;
            if (strcmp(dir, "up") == 0) {
                parsed_value |= JOYSTICK_DIRECTION_UP;
            } else if (strcmp(dir, "down") == 0) {
                parsed_value |= JOYSTICK_DIRECTION_DOWN;
            } else if (strcmp(dir, "left") == 0) {
                parsed_value |= JOYSTICK_DIRECTION_LEFT;
            } else if (strcmp(dir, "right") == 0) {
                parsed_value |= JOYSTICK_DIRECTION_RIGHT;
            } else if (strcmp(dir, "none") != 0 && strcmp(dir, "center") != 0) {
                *error_msg = "Invalid direction";
                return -1;
            }
        } else if (cJSON_IsArray(dir_item)) {
            int i;
            for (i = 0; i < cJSON_GetArraySize(dir_item); i++) {
                cJSON *d = cJSON_GetArrayItem(dir_item, i);
                if (cJSON_IsString(d)) {
                    const char *dir = d->valuestring;
                    if (strcmp(dir, "up") == 0) {
                        parsed_value |= JOYSTICK_DIRECTION_UP;
                    } else if (strcmp(dir, "down") == 0) {
                        parsed_value |= JOYSTICK_DIRECTION_DOWN;
                    } else if (strcmp(dir, "left") == 0) {
                        parsed_value |= JOYSTICK_DIRECTION_LEFT;
                    } else if (strcmp(dir, "right") == 0) {
                        parsed_value |= JOYSTICK_DIRECTION_RIGHT;
                    } else if (strcmp(dir, "none") != 0 && strcmp(dir, "center") != 0) {
                        *error_msg = "Invalid direction";
                        return -1;
                    }
                }
            }
        } else {
            *error_msg = "direction must be a string or array";
            return -1;
        }
    }

    /* Get optional fire button parameter */
    fire_item = params ? cJSON_GetObjectItem(params, "fire") : NULL;
    if (fire_item != NULL && cJSON_IsBool(fire_item)) {
        if (cJSON_IsTrue(fire_item)) {
            parsed_value |= 16;  /* Fire button bit */
        }
    }

    *port = parsed_port - 1;
    *value = parsed_value;
    *error_msg = NULL;
    return 0;
}

/* An error when nothing is plugged into control port `port` (0-based): the
 * value would reach no device. Callers let a release (value 0) through, so a
 * stick held when its port was emptied can still be let go. Only an empty
 * port is refused, since other
 * devices (SNES pad adapters, Protopad, ...) read the joystick value too;
 * machines without the JoyPortNDevice resource are left alone. NULL if the
 * port is usable. */
static cJSON *joystick_port_empty_error(unsigned int port)
{
    char name[24];
    char msg[192];
    int device;

    snprintf(name, sizeof(name), "JoyPort%uDevice", port + 1);
    if (resources_get_int(name, &device) < 0 || device != JOYPORT_ID_NONE) {
        return NULL;
    }
    snprintf(msg, sizeof(msg),
             "Nothing is plugged into control port %u. Plug in a joystick with "
             "vice.machine.config.set {\"resources\": {\"%s\": 1}}",
             port + 1, name);
    return mcp_error(MCP_ERROR_INVALID_PARAMS, msg);
}

cJSON* mcp_tool_joystick_set(cJSON *params)
{
    cJSON *response;
    unsigned int port;
    uint16_t value;
    const char *error_msg;

    log_message(mcp_tools_log, "Joystick set request");

    if (parse_joystick_value(params, &port, &value, &error_msg) < 0) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, error_msg ? error_msg : "Invalid joystick parameters");
    }
    response = value != 0 ? joystick_port_empty_error(port) : NULL;
    if (response != NULL) {
        return response;
    }

    log_message(mcp_tools_log, "Setting joystick port %u to value 0x%04x", port, value);

    /* Set joystick state */
    joystick_set_value_absolute_now(port, value);

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "port", port + 1);
    cJSON_AddNumberToObject(response, "value", value);

    return response;
}

cJSON* mcp_tool_paddle_set(cJSON *params)
{
    cJSON *port_item = params ? cJSON_GetObjectItem(params, "port") : NULL;
    cJSON *x_item = params ? cJSON_GetObjectItem(params, "x") : NULL;
    cJSON *y_item = params ? cJSON_GetObjectItem(params, "y") : NULL;
    cJSON *response;

    if (!cJSON_IsNumber(port_item) || port_item->valuedouble != port_item->valueint ||
        (port_item->valueint != 1 && port_item->valueint != 2)) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Port must be 1 or 2");
    }
    if (!cJSON_IsNumber(x_item) || x_item->valuedouble != x_item->valueint ||
        x_item->valueint < 0 || x_item->valueint > 255 ||
        !cJSON_IsNumber(y_item) || y_item->valuedouble != y_item->valueint ||
        y_item->valueint < 0 || y_item->valueint > 255) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Paddle x and y must be integers from 0 to 255");
    }
    if (joyport_set_paddle_values(port_item->valueint - 1, x_item->valueint, y_item->valueint) < 0) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Paddle port unavailable on this machine");
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }
    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "port", port_item->valueint);
    cJSON_AddNumberToObject(response, "x", x_item->valueint);
    cJSON_AddNumberToObject(response, "y", y_item->valueint);
    return response;
}

cJSON* mcp_tool_joystick_tap(cJSON *params)
{
    cJSON *response;
    cJSON *duration_frames_item, *duration_ms_item;
    unsigned int port;
    uint16_t value;
    int duration_frames = 3;
    int duration_ms = 0;
    const char *error_msg;

    log_message(mcp_tools_log, "Joystick tap request");

    if (parse_joystick_value(params, &port, &value, &error_msg) < 0) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, error_msg ? error_msg : "Invalid joystick parameters");
    }
    response = value != 0 ? joystick_port_empty_error(port) : NULL;
    if (response != NULL) {
        return response;
    }

    duration_frames_item = params ? cJSON_GetObjectItem(params, "duration_frames") : NULL;
    duration_ms_item = params ? cJSON_GetObjectItem(params, "duration_ms") : NULL;

    if (duration_frames_item != NULL && cJSON_IsNumber(duration_frames_item)) {
        duration_frames = duration_frames_item->valueint;
        if (duration_frames < 1 || duration_frames > 300) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "duration_frames must be 1-300");
        }
    }

    if (duration_ms_item != NULL && cJSON_IsNumber(duration_ms_item)) {
        duration_ms = duration_ms_item->valueint;
        if (duration_ms < 1 || duration_ms > 5000) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "duration_ms must be 1-5000");
        }
        duration_frames = (duration_ms + 19) / 20;
        if (duration_frames < 1) {
            duration_frames = 1;
        }
    }

    joystick_set_value_absolute_now(port, value);
    if (add_pending_joystick_center(port, duration_frames) < 0) {
        joystick_set_value_absolute_now(port, 0);
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Failed to schedule joystick auto-center");
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "port", port + 1);
    cJSON_AddNumberToObject(response, "value", value);
    cJSON_AddNumberToObject(response, "duration_frames", duration_frames);
    if (duration_ms > 0) {
        cJSON_AddNumberToObject(response, "duration_ms", duration_ms);
    }
    cJSON_AddBoolToObject(response, "auto_center_scheduled", 1);

    return response;
}

/* Direct keyboard matrix control for games that scan the keyboard directly
 * Instead of going through KERNAL's keyboard buffer, this sets the CIA
 * keyboard matrix state directly.
 *
 * The C64 keyboard matrix:
 * - CIA1 port A ($DC00) selects rows (active low)
 * - CIA1 port B ($DC01) reads columns (active low)
 * - See C64 keyboard matrix diagram for key positions
 */

/* Structure to track pending matrix key releases using FRAME counting */
#define MAX_PENDING_KEY_RELEASES 16
typedef struct pending_key_release_s {
    int row;
    int col;
    int frames_remaining;  /* Frames until release (decremented each vsync) */
    int active;
} pending_key_release_t;

/* Structure to track pending VHK key releases (for key_press) */
typedef struct pending_vhk_key_release_s {
    signed long key_code;
    int modifiers;
    int frames_remaining;  /* Frames until release (decremented each vsync) */
    int active;
} pending_vhk_key_release_t;

/* Structure to track pending joystick auto-centers */
typedef struct pending_joystick_center_s {
    unsigned int port;
    int frames_remaining;  /* Frames until joystick returns to center */
    int active;
} pending_joystick_center_t;

static pending_key_release_t pending_key_releases[MAX_PENDING_KEY_RELEASES];
static pending_vhk_key_release_t pending_vhk_releases[MAX_PENDING_KEY_RELEASES];
static pending_joystick_center_t pending_joystick_centers[MAX_PENDING_KEY_RELEASES];
static int keyboard_pending_releases_initialized = 0;
static int vsync_callback_registered = 0;

/* Forward declarations */
static void mcp_keyboard_vsync_callback(void *unused);
static void mcp_keyboard_frame_trap(uint16_t addr, void *data);
static void mcp_keyboard_schedule_vsync_check(void);
static int add_pending_vhk_key_release(signed long key_code, int modifiers, int frames);

/**
 * One emulated frame of the pending key releases, joystick centers and VHK
 * keys: count it, and release whatever has waited its frames.
 *
 * This runs from a main CPU trap, not from the vsync callback itself.
 * vsync_do_vsync() runs execute_vsync_callbacks(), which loops until the
 * queue is empty (vice/src/vsync.c), so a callback that registers itself
 * from inside a callback runs again in the same vsync and never yields.
 * Counting frames there used up a whole hold in one vsync: a hold_frames=300
 * request released its key about one frame (0.011 s) after the press. The
 * trap runs at the next instruction boundary, after the vsync has returned,
 * so a registration made here waits for the next vsync.
 * vice.frame.advance counts its frames the same way.
 *
 * Uses FRAME COUNTING instead of clock comparison to avoid infinite loops.
 * Each frame decrements the frame counter. When it reaches 0, release the key.
 * A frame is an emulated frame (one vsync), never host time: the hold does
 * not change with the machine's speed, with warp mode, or while paused.
 */
static void mcp_keyboard_frame_trap(uint16_t addr, void *data)
{
    int i;
    int still_pending = 0;

    (void)addr;
    (void)data;

    /* Release all matrix keys whose frames have elapsed */
    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        if (pending_key_releases[i].active) {
            pending_key_releases[i].frames_remaining--;
            if (pending_key_releases[i].frames_remaining <= 0) {
                keyboard_set_keyarr(pending_key_releases[i].row,
                                   pending_key_releases[i].col, 0);
                log_message(mcp_tools_log, "Auto-released matrix key: row=%d, col=%d",
                           pending_key_releases[i].row, pending_key_releases[i].col);
                pending_key_releases[i].active = 0;
            } else {
                still_pending = 1;
            }
        }
    }

    /* Release all VHK keys whose frames have elapsed */
    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        if (pending_vhk_releases[i].active) {
            pending_vhk_releases[i].frames_remaining--;
            if (pending_vhk_releases[i].frames_remaining <= 0) {
                keyboard_key_released(pending_vhk_releases[i].key_code,
                                     pending_vhk_releases[i].modifiers);
                log_message(mcp_tools_log, "Auto-released VHK key: code=%ld, modifiers=0x%04x",
                           pending_vhk_releases[i].key_code,
                           (unsigned int)pending_vhk_releases[i].modifiers);
                pending_vhk_releases[i].active = 0;
            } else {
                still_pending = 1;
            }
        }
    }

    /* Center all joysticks whose tap duration has elapsed */
    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        if (pending_joystick_centers[i].active) {
            pending_joystick_centers[i].frames_remaining--;
            if (pending_joystick_centers[i].frames_remaining <= 0) {
                joystick_set_value_absolute_now(pending_joystick_centers[i].port, 0);
                log_message(mcp_tools_log, "Auto-centered joystick port %u",
                           pending_joystick_centers[i].port);
                pending_joystick_centers[i].active = 0;
            } else {
                still_pending = 1;
            }
        }
    }

    /* Clear the flag - we've processed this frame */
    vsync_callback_registered = 0;

    /* If there are still pending releases, register for the NEXT vsync. This
     * runs at an instruction boundary, with no vsync callback running, so the
     * registration is not drained again by the vsync that just ended. */
    if (still_pending) {
        mcp_keyboard_schedule_vsync_check();
    }
}

/**
 * Vsync callback: a frame is over. Count it from the trap, not here (see
 * mcp_keyboard_frame_trap() for why).
 */
static void mcp_keyboard_vsync_callback(void *unused)
{
    (void)unused;
    interrupt_maincpu_trigger_trap(mcp_keyboard_frame_trap, NULL);
}

/**
 * Schedule a vsync callback to check pending key releases.
 *
 * This is called after adding a pending release. It ensures we have
 * a vsync callback registered that will eventually release the key.
 */
static void mcp_keyboard_schedule_vsync_check(void)
{
    if (!vsync_callback_registered) {
        vsync_on_vsync_do(mcp_keyboard_vsync_callback, NULL);
        vsync_callback_registered = 1;
    }
}

/* Initialize the pending releases arrays (lazy init) */
static void mcp_keyboard_init_pending_releases(void)
{
    if (!keyboard_pending_releases_initialized) {
        memset(pending_key_releases, 0, sizeof(pending_key_releases));
        memset(pending_vhk_releases, 0, sizeof(pending_vhk_releases));
        memset(pending_joystick_centers, 0, sizeof(pending_joystick_centers));
        vsync_callback_registered = 0;
        keyboard_pending_releases_initialized = 1;
        log_message(mcp_tools_log, "Keyboard pending releases initialized (vsync-based)");
    }
}

/* Free slots in a pending-release pool. Callers check before pressing, so a
 * key is never left down with no release scheduled. */
static int free_key_release_slots(void)
{
    int i;
    int free_slots = 0;

    mcp_keyboard_init_pending_releases();
    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        free_slots += !pending_key_releases[i].active;
    }
    return free_slots;
}

static int free_vhk_release_slots(void)
{
    int i;
    int free_slots = 0;

    mcp_keyboard_init_pending_releases();
    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        free_slots += !pending_vhk_releases[i].active;
    }
    return free_slots;
}

/* Unit-test hook: forget every pending auto-release and the queued vsync
 * check (the tests run vsync callbacks by hand). */
void mcp_input_test_reset_pending(void)
{
    keyboard_pending_releases_initialized = 0;
    mcp_keyboard_init_pending_releases();
}

/* Add a pending matrix key release with frame count */
static int add_pending_key_release(int row, int col, int frames)
{
    int i;

    mcp_keyboard_init_pending_releases();

    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        if (!pending_key_releases[i].active) {
            pending_key_releases[i].row = row;
            pending_key_releases[i].col = col;
            pending_key_releases[i].frames_remaining = frames;
            pending_key_releases[i].active = 1;
            mcp_keyboard_schedule_vsync_check();
            log_message(mcp_tools_log, "Scheduled matrix key release: row=%d, col=%d, frames=%d",
                       row, col, frames);
            return 0;
        }
    }
    return -1;  /* No free slots */
}

/* Add a pending VHK key release with frame count */
static int add_pending_vhk_key_release(signed long key_code, int modifiers, int frames)
{
    int i;

    mcp_keyboard_init_pending_releases();

    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        if (!pending_vhk_releases[i].active) {
            pending_vhk_releases[i].key_code = key_code;
            pending_vhk_releases[i].modifiers = modifiers;
            pending_vhk_releases[i].frames_remaining = frames;
            pending_vhk_releases[i].active = 1;
            mcp_keyboard_schedule_vsync_check();
            log_message(mcp_tools_log, "Scheduled VHK key release: code=%ld, modifiers=0x%04x, frames=%d",
                       key_code, (unsigned int)modifiers, frames);
            return 0;
        }
    }
    return -1;  /* No free slots */
}

/* Add a pending joystick center with frame count */
static int add_pending_joystick_center(unsigned int port, int frames)
{
    int i;

    mcp_keyboard_init_pending_releases();

    for (i = 0; i < MAX_PENDING_KEY_RELEASES; i++) {
        if (!pending_joystick_centers[i].active) {
            pending_joystick_centers[i].port = port;
            pending_joystick_centers[i].frames_remaining = frames;
            pending_joystick_centers[i].active = 1;
            mcp_keyboard_schedule_vsync_check();
            log_message(mcp_tools_log, "Scheduled joystick center: port=%u, frames=%d",
                       port, frames);
            return 0;
        }
    }
    return -1;
}

/* Maps a C64 key name (case-insensitive) to its matrix position. *shift is
 * set for UP and LEFT, which on the C64 are SHIFT + CRSR DOWN / CRSR RIGHT. */
static int matrix_key_name_to_row_col(const char *key, int *row, int *col, int *shift)
{
    char normalized[16];
    size_t len;
    size_t i;

    if (key == NULL || row == NULL || col == NULL || shift == NULL) {
        return -1;
    }
    *shift = 0;

    len = strlen(key);
    if (len == 0 || len >= sizeof(normalized)) {
        return -1;
    }

    for (i = 0; i < len; i++) {
        normalized[i] = (char)toupper((unsigned char)key[i]);
    }
    normalized[len] = '\0';

    if (strcmp(normalized, "SPACE") == 0)       { *row = 7; *col = 4; return 0; }
    if (strcmp(normalized, "RETURN") == 0)      { *row = 0; *col = 1; return 0; }
    if (strcmp(normalized, "ENTER") == 0)       { *row = 0; *col = 1; return 0; }
    if (strcmp(normalized, "STOP") == 0)        { *row = 7; *col = 7; return 0; }
    if (strcmp(normalized, "RUNSTOP") == 0)     { *row = 7; *col = 7; return 0; }
    if (strcmp(normalized, "F1") == 0)          { *row = 0; *col = 4; return 0; }
    if (strcmp(normalized, "F3") == 0)          { *row = 0; *col = 5; return 0; }
    if (strcmp(normalized, "F5") == 0)          { *row = 0; *col = 6; return 0; }
    if (strcmp(normalized, "F7") == 0)          { *row = 0; *col = 3; return 0; }
    if (strcmp(normalized, "UP") == 0)          { *row = 0; *col = 7; *shift = 1; return 0; }
    if (strcmp(normalized, "DOWN") == 0)        { *row = 0; *col = 7; return 0; }
    if (strcmp(normalized, "LEFT") == 0)        { *row = 0; *col = 2; *shift = 1; return 0; }
    if (strcmp(normalized, "RIGHT") == 0)       { *row = 0; *col = 2; return 0; }
    if (strcmp(normalized, "LSHIFT") == 0)      { *row = 1; *col = 7; return 0; }
    if (strcmp(normalized, "RSHIFT") == 0)      { *row = 6; *col = 4; return 0; }
    if (strcmp(normalized, "SHIFT") == 0)       { *row = 1; *col = 7; return 0; }
    if (strcmp(normalized, "CTRL") == 0)        { *row = 7; *col = 2; return 0; }
    if (strcmp(normalized, "CONTROL") == 0)     { *row = 7; *col = 2; return 0; }
    if (strcmp(normalized, "CBM") == 0)         { *row = 7; *col = 5; return 0; }
    if (strcmp(normalized, "C=") == 0)          { *row = 7; *col = 5; return 0; }
    if (strcmp(normalized, "HOME") == 0)        { *row = 6; *col = 3; return 0; }
    if (strcmp(normalized, "CLR") == 0)         { *row = 6; *col = 3; return 0; }
    if (strcmp(normalized, "DEL") == 0)         { *row = 0; *col = 0; return 0; }
    if (strcmp(normalized, "INST") == 0)        { *row = 0; *col = 0; return 0; }
    if (strcmp(normalized, "POUND") == 0)       { *row = 6; *col = 0; return 0; }
    if (strcmp(normalized, "ARROWUP") == 0)     { *row = 6; *col = 6; return 0; }
    if (strcmp(normalized, "ARROWLEFT") == 0)   { *row = 7; *col = 1; return 0; }
    if (strcmp(normalized, "PLUS") == 0)        { *row = 5; *col = 0; return 0; }
    if (strcmp(normalized, "MINUS") == 0)       { *row = 5; *col = 3; return 0; }
    if (strcmp(normalized, "ASTERISK") == 0)    { *row = 6; *col = 1; return 0; }
    if (strcmp(normalized, "AT") == 0)          { *row = 5; *col = 6; return 0; }
    if (strcmp(normalized, "COLON") == 0)       { *row = 5; *col = 5; return 0; }
    if (strcmp(normalized, "SEMICOLON") == 0)   { *row = 6; *col = 2; return 0; }
    if (strcmp(normalized, "EQUALS") == 0)      { *row = 6; *col = 5; return 0; }
    if (strcmp(normalized, "COMMA") == 0)       { *row = 5; *col = 7; return 0; }
    if (strcmp(normalized, "PERIOD") == 0)      { *row = 5; *col = 4; return 0; }
    if (strcmp(normalized, "SLASH") == 0)       { *row = 6; *col = 7; return 0; }

    if (len == 1 && normalized[0] >= 'A' && normalized[0] <= 'Z') {
        static const int letter_map[26][2] = {
            {1,2}, /* A */ {3,4}, /* B */ {2,4}, /* C */ {2,2}, /* D */
            {1,6}, /* E */ {2,5}, /* F */ {3,2}, /* G */ {3,5}, /* H */
            {4,1}, /* I */ {4,2}, /* J */ {4,5}, /* K */ {5,2}, /* L */
            {4,4}, /* M */ {4,7}, /* N */ {4,6}, /* O */ {5,1}, /* P */
            {7,6}, /* Q */ {2,1}, /* R */ {1,5}, /* S */ {2,6}, /* T */
            {3,6}, /* U */ {3,7}, /* V */ {1,1}, /* W */ {2,7}, /* X */
            {3,1}, /* Y */ {1,4}, /* Z */
        };
        int idx = normalized[0] - 'A';
        *row = letter_map[idx][0];
        *col = letter_map[idx][1];
        return 0;
    }

    if (len == 1 && normalized[0] >= '0' && normalized[0] <= '9') {
        static const int num_map[10][2] = {
            {4,3}, /* 0 */ {7,0}, /* 1 */ {7,3}, /* 2 */ {1,0}, /* 3 */
            {1,3}, /* 4 */ {2,0}, /* 5 */ {2,3}, /* 6 */ {3,0}, /* 7 */
            {3,3}, /* 8 */ {4,0}, /* 9 */
        };
        int idx = normalized[0] - '0';
        *row = num_map[idx][0];
        *col = num_map[idx][1];
        return 0;
    }

    return -1;
}

static int matrix_key_item_to_row_col(cJSON *item, int *row, int *col, int *shift)
{
    if (item == NULL) {
        return -1;
    }
    *shift = 0;

    if (cJSON_IsString(item)) {
        return matrix_key_name_to_row_col(item->valuestring, row, col, shift);
    }

    if (cJSON_IsObject(item)) {
        cJSON *key_item = cJSON_GetObjectItem(item, "key");
        cJSON *row_item = cJSON_GetObjectItem(item, "row");
        cJSON *col_item = cJSON_GetObjectItem(item, "col");

        if (key_item != NULL && cJSON_IsString(key_item)) {
            return matrix_key_name_to_row_col(key_item->valuestring, row, col, shift);
        }

        if (row_item != NULL && col_item != NULL && cJSON_IsNumber(row_item) && cJSON_IsNumber(col_item)) {
            *row = row_item->valueint;
            *col = col_item->valueint;
            if (*row < 0 || *row > 7 || *col < 0 || *col > 7) {
                return -1;
            }
            return 0;
        }
    }

    return -1;
}

cJSON* mcp_tool_keyboard_matrix(cJSON *params)
{
    cJSON *response, *row_item, *col_item, *pressed_item, *key_item;
    cJSON *hold_frames_item, *hold_ms_item;
    int row;
    int col;
    int shift = 0;    /* UP/LEFT: also SHIFT (row 1, col 7) */
    int pressed = 1;  /* Default: press the key */
    int hold_frames = 0;
    int hold_ms = 0;

    log_message(mcp_tools_log, "Handling vice.keyboard.matrix");

    if (params == NULL) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing parameters");
    }

    /* Option 1: Direct row/col specification */
    row_item = cJSON_GetObjectItem(params, "row");
    col_item = cJSON_GetObjectItem(params, "col");

    /* Option 2: Named key (common keys mapped to row/col) */
    key_item = cJSON_GetObjectItem(params, "key");

    /* Get pressed state (optional, default true) */
    pressed_item = cJSON_GetObjectItem(params, "pressed");
    if (pressed_item != NULL && cJSON_IsBool(pressed_item)) {
        pressed = cJSON_IsTrue(pressed_item);
    }

    if (key_item != NULL && cJSON_IsString(key_item)) {
        /* C64 keyboard matrix (row, col): https://sta.c64.org/cbm64kbdlay.html */
        if (matrix_key_name_to_row_col(key_item->valuestring, &row, &col, &shift) < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "Unknown key name");
        }
    }
    else if (cJSON_IsNumber(row_item) && cJSON_IsNumber(col_item)) {
        row = row_item->valueint;
        col = col_item->valueint;

        if (row < 0 || row > 7 || col < 0 || col > 7) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "Row and col must be 0-7");
        }
    }
    else {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Either 'key' name or 'row'/'col' required");
    }

    /* Get hold duration parameters */
    hold_frames_item = cJSON_GetObjectItem(params, "hold_frames");
    hold_ms_item = cJSON_GetObjectItem(params, "hold_ms");

    if (hold_frames_item != NULL && cJSON_IsNumber(hold_frames_item)) {
        hold_frames = hold_frames_item->valueint;
        if (hold_frames < 0 || hold_frames > 300) {  /* Max 5 seconds at 60Hz */
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "hold_frames must be 0-300");
        }
    }

    if (hold_ms_item != NULL && cJSON_IsNumber(hold_ms_item)) {
        hold_ms = hold_ms_item->valueint;
        if (hold_ms < 0 || hold_ms > 5000) {  /* Max 5 seconds */
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "hold_ms must be 0-5000");
        }
        /* Convert ms to frames: 50fps (PAL) = 20ms/frame, round up, minimum 1 */
        hold_frames = (hold_ms + 19) / 20;
        if (hold_frames < 1) hold_frames = 1;
    }

    if (pressed && hold_frames > 0 && free_key_release_slots() < 1 + shift) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, NO_RELEASE_SLOT_MESSAGE);
    }

    /* Set or release the key in VICE's keyboard matrix */
    if (pressed) {
        if (shift) {
            keyboard_set_keyarr(1, 7, 1);
        }
        keyboard_set_keyarr(row, col, 1);
        log_message(mcp_tools_log, "Key pressed: row=%d, col=%d%s", row, col, shift ? " + SHIFT" : "");

        /* Schedule auto-release if hold duration specified (slots are free) */
        if (hold_frames > 0) {
            add_pending_key_release(row, col, hold_frames);
            if (shift) {
                add_pending_key_release(1, 7, hold_frames);
            }
        }
    } else {
        keyboard_set_keyarr(row, col, 0);
        if (shift) {
            keyboard_set_keyarr(1, 7, 0);
        }
        log_message(mcp_tools_log, "Key released: row=%d, col=%d%s", row, col, shift ? " + SHIFT" : "");
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "row", row);
    cJSON_AddNumberToObject(response, "col", col);
    cJSON_AddBoolToObject(response, "pressed", pressed);
    if (shift) {
        cJSON_AddBoolToObject(response, "shift", 1);
    }

    /* Report scheduled auto-release if applicable */
    if (hold_frames > 0 && pressed) {
        cJSON_AddNumberToObject(response, "hold_frames", hold_frames);
        if (hold_ms > 0) {
            cJSON_AddNumberToObject(response, "hold_ms", hold_ms);
        }
        cJSON_AddBoolToObject(response, "auto_release_scheduled", 1);
    }

    return response;
}

cJSON* mcp_tool_keyboard_chord(cJSON *params)
{
    cJSON *response;
    cJSON *keys_item, *hold_frames_item, *hold_ms_item;
    cJSON *pressed_array;
    int rows[MAX_PENDING_KEY_RELEASES + 1];
    int cols[MAX_PENDING_KEY_RELEASES + 1];
    int key_count;
    int requested;
    int need_shift = 0;
    int have_shift = 0;
    int hold_frames = 3;
    int hold_ms = 0;
    int i;

    log_message(mcp_tools_log, "Handling vice.keyboard.chord");

    if (params == NULL) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing parameters");
    }

    keys_item = cJSON_GetObjectItem(params, "keys");
    if (keys_item == NULL || !cJSON_IsArray(keys_item)) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "Missing or invalid keys array");
    }

    requested = cJSON_GetArraySize(keys_item);
    if (requested < 1 || requested > MAX_PENDING_KEY_RELEASES) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "keys length must be 1-16");
    }

    for (i = 0; i < requested; i++) {
        cJSON *key_item = cJSON_GetArrayItem(keys_item, i);
        int shift;

        if (matrix_key_item_to_row_col(key_item, &rows[i], &cols[i], &shift) < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "Invalid key entry in keys array");
        }
        need_shift |= shift;
        have_shift |= (rows[i] == 1 && cols[i] == 7);
    }
    key_count = requested;

    /* UP/LEFT are SHIFT + CRSR DOWN/RIGHT: add LSHIFT unless already there */
    if (need_shift && !have_shift) {
        if (key_count >= MAX_PENDING_KEY_RELEASES) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "keys length must be 1-16, counting the SHIFT that UP/LEFT add");
        }
        rows[key_count] = 1;
        cols[key_count] = 7;
        key_count++;
    }

    hold_frames_item = cJSON_GetObjectItem(params, "hold_frames");
    hold_ms_item = cJSON_GetObjectItem(params, "hold_ms");

    if (hold_frames_item != NULL && cJSON_IsNumber(hold_frames_item)) {
        hold_frames = hold_frames_item->valueint;
        if (hold_frames < 1 || hold_frames > 300) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "hold_frames must be 1-300");
        }
    }

    if (hold_ms_item != NULL && cJSON_IsNumber(hold_ms_item)) {
        hold_ms = hold_ms_item->valueint;
        if (hold_ms < 1 || hold_ms > 5000) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS, "hold_ms must be 1-5000");
        }
        hold_frames = (hold_ms + 19) / 20;
        if (hold_frames < 1) {
            hold_frames = 1;
        }
    }

    if (free_key_release_slots() < key_count) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, NO_RELEASE_SLOT_MESSAGE);
    }

    for (i = 0; i < key_count; i++) {
        keyboard_set_keyarr(rows[i], cols[i], 1);
    }
    for (i = 0; i < key_count; i++) {
        add_pending_key_release(rows[i], cols[i], hold_frames);
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddNumberToObject(response, "hold_frames", hold_frames);
    if (hold_ms > 0) {
        cJSON_AddNumberToObject(response, "hold_ms", hold_ms);
    }
    pressed_array = cJSON_CreateArray();
    if (pressed_array != NULL) {
        for (i = 0; i < key_count; i++) {
            cJSON *entry = cJSON_CreateObject();
            if (entry != NULL) {
                cJSON_AddNumberToObject(entry, "row", rows[i]);
                cJSON_AddNumberToObject(entry, "col", cols[i]);
                cJSON_AddItemToArray(pressed_array, entry);
            }
        }
        cJSON_AddItemToObject(response, "keys", pressed_array);
    }
    cJSON_AddBoolToObject(response, "auto_release_scheduled", 1);

    return response;
}
