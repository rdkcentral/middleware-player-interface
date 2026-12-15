/*
 * If not stated otherwise in this file or this component's license file the
 * following copyright and licenses apply:
 *
 * Copyright 2024 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <string.h>
#include <glib.h>
#include <gst/gst.h>
#include <gst/base/gstbytereader.h>
#include <gst/video/gstvideotimecode.h>
#include <gst/video/gstvideometa.h>

GType _gst_caps_type = 0;
GType _gst_buffer_type = 0;


/* Test hooks: record the arguments of the most recent time code meta request. */
guint g_mockTimeCodeMetaCount = 0;
guint g_mockTimeCodeHours = 0;
guint g_mockTimeCodeMinutes = 0;
guint g_mockTimeCodeSeconds = 0;
guint g_mockTimeCodeFrames = 0;

GstVideoTimeCodeMeta * gst_buffer_add_video_time_code_meta_full(
																GstBuffer * buffer,
																guint fps_n,
																guint fps_d,
																GDateTime * latest_daily_jam,
																GstVideoTimeCodeFlags flags,
																guint hours,
																guint minutes,
																guint seconds,
																guint frames,
																guint field_count)
{
	g_mockTimeCodeMetaCount++;
	g_mockTimeCodeHours = hours;
	g_mockTimeCodeMinutes = minutes;
	g_mockTimeCodeSeconds = seconds;
	g_mockTimeCodeFrames = frames;
	return NULL;
}

/* Fallback map data returned for any buffer not registered via MockGstBufferSetMapData(). */
const guint8 *g_mockGstMapData = NULL;
gsize g_mockGstMapSize = 0;

#define MOCK_GST_MAX_MAPPED_BUFFERS 8

static struct
{
	GstBuffer *buffer;
	guint8 *data;
	gsize size;
} mockMappedBuffers[MOCK_GST_MAX_MAPPED_BUFFERS];

void MockGstBufferSetMapData(GstBuffer *buffer, guint8 *data, gsize size)
{
	int freeSlot = -1;
	for (int i = 0; i < MOCK_GST_MAX_MAPPED_BUFFERS; i++)
	{
		if (mockMappedBuffers[i].buffer == buffer)
		{
			freeSlot = i;
			break;
		}
		if (freeSlot < 0 && mockMappedBuffers[i].buffer == NULL)
		{
			freeSlot = i;
		}
	}
	if (freeSlot >= 0)
	{
		mockMappedBuffers[freeSlot].buffer = buffer;
		mockMappedBuffers[freeSlot].data = data;
		mockMappedBuffers[freeSlot].size = size;
	}
}

void MockGstBufferClearMapData(void)
{
	memset(mockMappedBuffers, 0, sizeof(mockMappedBuffers));
}

/* Buffers created by gst_buffer_new_allocate() keep real storage so that gst_buffer_fill() and gst_buffer_map() round-trip data. */
typedef struct MockAllocatedBuffer
{
	GstBuffer *buffer;
	guint8 *data;
	gsize size;
	struct MockAllocatedBuffer *next;
} MockAllocatedBuffer;

static MockAllocatedBuffer *mockAllocatedBuffers = NULL;

static MockAllocatedBuffer *findAllocatedBuffer(GstBuffer *buffer)
{
	for (MockAllocatedBuffer *entry = mockAllocatedBuffers; entry; entry = entry->next)
	{
		if (buffer && entry->buffer == buffer)
		{
			return entry;
		}
	}
	return NULL;
}

gboolean gst_buffer_map(GstBuffer *buffer, GstMapInfo *info, GstMapFlags flags)
{
	MockAllocatedBuffer *allocated = findAllocatedBuffer(buffer);
	if (allocated)
	{
		info->data = allocated->data;
		info->size = allocated->size;
		return TRUE;
	}
	for (int i = 0; i < MOCK_GST_MAX_MAPPED_BUFFERS; i++)
	{
		if (buffer && mockMappedBuffers[i].buffer == buffer)
		{
			info->data = mockMappedBuffers[i].data;
			info->size = mockMappedBuffers[i].size;
			return TRUE;
		}
	}
	if (g_mockGstMapData)
	{
		info->data = (guint8 *)g_mockGstMapData;
		info->size = g_mockGstMapSize;
	}
	return TRUE;
}

void gst_buffer_unmap(GstBuffer *buffer, GstMapInfo *info)
{
}

GstBuffer *gst_buffer_new_allocate(GstAllocator *allocator, gsize size, GstAllocationParams *params)
{
	MockAllocatedBuffer *entry = g_new0(MockAllocatedBuffer, 1);
	entry->buffer = g_new0(GstBuffer, 1);
	entry->data = g_malloc0(size ? size : 1);
	entry->size = size;
	entry->next = mockAllocatedBuffers;
	mockAllocatedBuffers = entry;
	return entry->buffer;
}

gsize gst_buffer_fill(GstBuffer *buffer, gsize offset, gconstpointer src, gsize size)
{
	MockAllocatedBuffer *entry = findAllocatedBuffer(buffer);
	if (!entry || offset > entry->size)
	{
		return 0;
	}
	gsize count = size < entry->size - offset ? size : entry->size - offset;
	memcpy(entry->data + offset, src, count);
	return count;
}

void gst_mini_object_unref(GstMiniObject *mini_object)
{
}

GstByteReader *gst_byte_reader_new(const guint8 *data, guint size)
{
	static GstByteReader byte_reader;
	byte_reader.data = data;
	byte_reader.size = data ? size : 0;
	byte_reader.byte = 0;
	return &byte_reader;
}

gboolean gst_byte_reader_set_pos(GstByteReader *reader, guint pos)
{
	if (pos > reader->size)
	{
		return FALSE;
	}
	reader->byte = pos;
	return TRUE;
}

void gst_byte_reader_free(GstByteReader *reader)
{
}

gboolean gst_caps_is_empty (const GstCaps * caps)
{
	return FALSE;
}

GstMeta * gst_buffer_get_meta (GstBuffer * buffer, GType api)
{
	return NULL;
}

GstStructure * gst_structure_new (const gchar * name, const gchar * firstfield, ...)
{
	return NULL;
}

void gst_structure_set (GstStructure * structure, const gchar * field, ...)
{
}

GstProtectionMeta * gst_buffer_add_protection_meta (GstBuffer * buffer, GstStructure * info)
{
	return NULL;
}

GType gst_protection_meta_api_get_type (void)
{
	return 0;
}

void g_object_get(gpointer object, const gchar *first_property_name, ...)
{
}
