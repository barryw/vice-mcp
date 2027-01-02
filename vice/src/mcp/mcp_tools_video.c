/*
 * mcp_tools_video.c - MCP video recording tool handlers
 *
 * Written by:
 *  Timothy Tacker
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
 *  USA.
 */

#include "mcp_tools_internal.h"

#include <sys/wait.h>
#include <unistd.h>

#include "machine.h"
#include "machine-video.h"
#include "resources.h"
#include "screenshot.h"

/* =========================================================================
 * Video Recording
 * ========================================================================= */

/* ---------- Helper: select display canvas ---------- */

/* mcp_display_select is defined (non-static) in mcp_tools_display.c,
 * declared in mcp_tools_internal.h. */

/* ---------- Helper: set driver-specific integer resources ---------- */

static int set_int_resource(cJSON *params, const char *driver,
                            const char *param_name, const char *resource_suffix)
{
    cJSON *item = cJSON_GetObjectItem(params, param_name);
    char resource_name[64];
    int val;

    if (item == NULL || !cJSON_IsNumber(item)) {
        return 0;  /* Not provided - skip */
    }

    val = item->valueint;
    snprintf(resource_name, sizeof(resource_name), "%s%s", driver, resource_suffix);

    if (resources_set_int(resource_name, val) != 0) {
        return -1;
    }
    return 0;
}

static int set_string_resource(cJSON *params, const char *driver,
                               const char *param_name, const char *resource_suffix)
{
    cJSON *item = cJSON_GetObjectItem(params, param_name);
    char resource_name[64];
    const char *val;

    if (item == NULL || !cJSON_IsString(item)) {
        return 0;  /* Not provided - skip */
    }

    val = item->valuestring;
    snprintf(resource_name, sizeof(resource_name), "%s%s", driver, resource_suffix);

    if (resources_set_string(resource_name, val) != 0) {
        return -1;
    }
    return 0;
}

/* ---------- Helper: ffmpeg version string ---------- */

/* Run 'ffmpeg -version' and extract the version string (e.g., "6.0").
 * Returns a malloc'd string that the caller must free, or NULL on failure. */
static char *ffmpeg_version_string(void)
{
    int pipefd[2];
    pid_t pid;
    char buf[1024];
    char *version = NULL;

    if (pipe(pipefd) < 0) {
        return NULL;
    }

    pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return NULL;
    }

    if (pid == 0) {
        /* Child: redirect stdout to the pipe and run ffmpeg -version */
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        execlp("ffmpeg", "ffmpeg", "-version", NULL);
        _exit(127);
    }

    /* Parent: read ffmpeg's stdout */
    close(pipefd[1]);

    ssize_t n = read(pipefd[0], buf, sizeof(buf) - 1);
    close(pipefd[0]);

    waitpid(pid, NULL, 0);

    if (n <= 0) {
        return NULL;
    }

    buf[n] = '\0';

    /* Find "version " in the output (e.g., "ffmpeg version 6.0") */
    char *ver_start = strstr(buf, "version ");
    if (ver_start == NULL) {
        return NULL;
    }

    ver_start += strlen("version ");

    /* Extract until whitespace or newline */
    char *ver_end = ver_start;
    while (*ver_end && *ver_end != ' ' && *ver_end != '\n' && *ver_end != '\r') {
        ver_end++;
    }

    size_t ver_len = ver_end - ver_start;
    version = malloc(ver_len + 1);
    if (version == NULL) {
        return NULL;
    }

    memcpy(version, ver_start, ver_len);
    version[ver_len] = '\0';

    return version;
}

/* ---------- Common start logic ---------- */

/* driver is "FFMPEG" or "ZMBV" - used both as the screenshot driver name
 * and as the prefix for VICE resource names (e.g. FFMPEGVideoCodec,
 * ZMBVAudioCodec). */
static cJSON *video_start_common(cJSON *params, const char *driver)
{
    cJSON *response;
    cJSON *path_item;
    const char *path;
    const char *display = NULL;
    const char *error = NULL;
    int canvas_num;
    struct video_canvas_s *canvas;
    char *ffmpeg_version = NULL;

    log_message(mcp_tools_log, "Handling vice.video.start_%s", driver);

    /* Refuse if already recording - only one driver can record at a time */
    if (screenshot_is_recording()) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS,
                         "Video recording is already in progress. "
                         "Call vice.video.stop before starting a new recording.");
    }

    /* Parse path (required) */
    path_item = cJSON_GetObjectItem(params, "path");
    if (path_item == NULL || !cJSON_IsString(path_item)) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS,
                         "Missing or invalid 'path' parameter. "
                         "Expected a string file path.");
    }
    path = path_item->valuestring;
    if (path == NULL || path[0] == '\0') {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, "path must not be empty");
    }

    /* Select display/canvas */
    canvas_num = mcp_display_select(params, &display, &error);
    if (canvas_num < 0) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS, error);
    }

    /* Set driver-specific resources from parameters (optional) */
    if (strcmp(driver, "FFMPEG") == 0) {
        if (set_string_resource(params, driver, "format", "Format") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set FFMPEGFormat");
        }
        if (set_int_resource(params, driver, "audio_codec", "AudioCodec") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set FFMPEGAudioCodec");
        }
        if (set_int_resource(params, driver, "video_codec", "VideoCodec") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set FFMPEGVideoCodec");
        }
        if (set_int_resource(params, driver, "audio_bitrate", "AudioBitrate") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set FFMPEGAudioBitrate");
        }
        if (set_int_resource(params, driver, "video_bitrate", "VideoBitrate") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set FFMPEGVideoBitrate");
        }
        {
            cJSON *hf_item = cJSON_GetObjectItem(params, "halve_framerate");
            if (hf_item != NULL && cJSON_IsBool(hf_item)) {
                int hf_val = cJSON_IsTrue(hf_item) ? 1 : 0;
                if (resources_set_int("FFMPEGVideoHalveFramerate", hf_val) != 0) {
                    return mcp_error(MCP_ERROR_INVALID_PARAMS,
                                     "Failed to set FFMPEGVideoHalveFramerate");
                }
            }
        }
    } else if (strcmp(driver, "ZMBV") == 0) {
        if (set_string_resource(params, driver, "format", "Format") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set ZMBVFormat");
        }
        if (set_int_resource(params, driver, "audio_codec", "AudioCodec") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set ZMBVAudioCodec");
        }
        if (set_int_resource(params, driver, "video_codec", "VideoCodec") < 0) {
            return mcp_error(MCP_ERROR_INVALID_PARAMS,
                             "Failed to set ZMBVVideoCodec");
        }
    }

    /* Get the video canvas */
    canvas = machine_video_canvas_get((unsigned int)canvas_num);
    if (canvas == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Cannot get video canvas");
    }

    /* Start recording */
    if (strcmp(driver, "FFMPEG") == 0) {
        ffmpeg_version = ffmpeg_version_string();
        if (ffmpeg_version == NULL) {
            return mcp_error(MCP_ERROR_INTERNAL_ERROR,
                             "Failed to start FFMPEG recording: ffmpeg binary not found");
        }
    }

    if (screenshot_save(driver, path, canvas) != 0) {
        char err_msg[256];
        snprintf(err_msg, sizeof(err_msg), "Failed to start %s recording", driver);
        free(ffmpeg_version);
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, err_msg);
    }

    /* Verify recording actually started */
    if (!screenshot_is_recording()) {
        char err_msg[256];
        snprintf(err_msg, sizeof(err_msg),
                 "Failed to start %s recording: encoder not available", driver);
        free(ffmpeg_version);
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, err_msg);
    }

    response = cJSON_CreateObject();
    if (response == NULL) {
        free(ffmpeg_version);
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "path", path);
    cJSON_AddStringToObject(response, "display", display);

    if (ffmpeg_version != NULL) {
        cJSON_AddStringToObject(response, "ffmpeg_version", ffmpeg_version);
        free(ffmpeg_version);
    }

    log_message(mcp_tools_log, "Started %s recording: path=%s, display=%s",
                driver, path, display);

    return response;
}

/* ---------- Tool handlers ---------- */

cJSON* mcp_tool_video_start_ffmpeg(cJSON *params)
{
    return video_start_common(params, "FFMPEG");
}

cJSON* mcp_tool_video_start_zmbv(cJSON *params)
{
    return video_start_common(params, "ZMBV");
}

cJSON* mcp_tool_video_stop(cJSON *params)
{
    cJSON *response;

    (void)params;

    log_message(mcp_tools_log, "Handling vice.video.stop");

    if (!screenshot_is_recording()) {
        return mcp_error(MCP_ERROR_INVALID_PARAMS,
                         "Video recording is not in progress. "
                         "Call vice.video.start_zmbv or vice.video.start_ffmpeg first.");
    }

    screenshot_stop_recording();

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddStringToObject(response, "status", "ok");
    cJSON_AddStringToObject(response, "action", "stopped");

    return response;
}

cJSON* mcp_tool_video_status(cJSON *params)
{
    cJSON *response;
    int recording;

    (void)params;

    log_message(mcp_tools_log, "Handling vice.video.status");

    recording = screenshot_is_recording();

    response = cJSON_CreateObject();
    if (response == NULL) {
        return mcp_error(MCP_ERROR_INTERNAL_ERROR, "Out of memory");
    }

    cJSON_AddBoolToObject(response, "recording", recording ? 1 : 0);

    return response;
}
