/*
 * If not stated otherwise in this file or this component's license file the
 * following copyright and licenses apply:
 *
 * Copyright 2025 RDK Management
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

/**
 *  @file PlayerRialtoCCManager.cpp
 *
 *  @brief Impl of Rialto ClosedCaption integration layer
 *
 */
#include "PlayerRialtoCCManager.h"
#include "PlayerLogManager.h" // Included for MW_LOG
#include <glib-object.h>  // Included for g_object_set
#include <cctype> // std::isdigit()

/**
 * @brief stores Handle
 */
int PlayerRialtoCCManager::Initialize(void * handle)
{
	MW_LOG_INFO("PlayerRialtoCCManager::Initialize(%p) called", handle);

	// Held for the whole handle-assignment + configuration sequence so a
	// concurrent Initialize()/SetTrack() call can't interleave and configure
	// the wrong handle (or leave this handle unconfigured).
	MW_LOG_WARN("PlayerRialtoCCManager::Initialize waiting for control mutex; handle=%p", handle);
	std::lock_guard<std::mutex> lock(mControlMutex);
	MW_LOG_WARN("PlayerRialtoCCManager::Initialize acquired control mutex; handle=%p", handle);
	const bool changedHandle = (handle != mSubtitleControlHandle);
	mSubtitleControlHandle = handle;

	if (mTrack.empty())
	{
		// Apps expect to render default CC as CC1, so set that here in case
		// they do not explicitly call SetTrack().
		MW_LOG_INFO("PlayerRialtoCCManager::Setting default to \"CC1\"");
		(void) SetTrackLocked("CC1", eCLOSEDCAPTION_FORMAT_DEFAULT);
	}
	else if (changedHandle)
	{
		// Configure the new handle.
		(void) SetTrackLocked(mTrack, mTrackFormat);
	}

	MW_LOG_WARN("PlayerRialtoCCManager::Initialize completed under control mutex");
	return 0;
}

/**
 *  @brief Gets Handle or ID, Every client using subtec must call GetId in the beginning, save id, which is required for Release function.
 */
int PlayerRialtoCCManager::GetId()
{
    std::lock_guard<std::mutex> lock(mIdLock);
    mId++;
    mIdSet.insert(mId);
	MW_LOG_INFO("PlayerRialtoCCManager::id:%d,users:%d", mId, mIdSet.size());
    return mId;
}

/**
 *  @brief Reset internal state.
 */
void PlayerRialtoCCManager::ResetState()
{
	MW_LOG_INFO("PlayerRialtoCCManager::Resetting");
	MW_LOG_WARN("PlayerRialtoCCManager::ResetState waiting for control mutex");
	std::lock_guard<std::mutex> lock(mControlMutex);
	MW_LOG_WARN("PlayerRialtoCCManager::ResetState acquired control mutex");
	EnsureRendererCommsInitialized();
	MW_LOG_WARN("PlayerCCManagerBase::mEnabled=%d", mEnabled);
	MW_LOG_INFO("PlayerRialtoCCManager::muting");
	StopRenderingLocked();
	ResetTrackState();
	mSubtitleControlHandle = nullptr;
	MW_LOG_WARN("PlayerRialtoCCManager::ResetState cleared handle under control mutex");
}

/**
 *  @brief Release CC resources
 */
void PlayerRialtoCCManager::Release(int id)
{
    std::lock_guard<std::mutex> lock(mIdLock);
    if (mIdSet.erase(id) > 0)
    {
		int id_size = mIdSet.size();
		MW_LOG_INFO("PlayerRialtoCCManager::users:%d", id_size);

		if (0 == id_size)
		{
			// Last user has released.
			// Note that this instance can be re-used later.
			// Therefore, ensure the state is reset so that it is the same as a
			// newly constructed instance.
			ResetState();
		}
	}
	else
	{
		MW_LOG_WARN("PlayerRialtoCCManager::ID:%d not found", id);
	}

	return;
}

/**
 *  @brief Clear mSubtitleControlHandle if it currently equals handle
 */
void PlayerRialtoCCManager::InvalidateHandle(void *handle)
{
	// Holding mControlMutex blocks until any SetTrack() / StartRendering() /
	// StopRendering() call already in progress on the old handle has
	// returned, so the caller can safely destroy the handle owner once this
	// call returns.
	std::lock_guard<std::mutex> lock(mControlMutex);
	if (handle != nullptr && mSubtitleControlHandle == handle)
	{
		mSubtitleControlHandle = nullptr;
		MW_LOG_WARN("PlayerRialtoCCManager::handle:%p invalidated ahead of Release()", handle);
	}
}

/**
 *  @brief Set CC track
 */
int PlayerRialtoCCManager::SetTrack(const std::string &track, const CCFormat format)
{
	// mTrack/mTrackFormat are shared with Initialize() and ResetState(), so
	// they must be updated under the same lock as mSubtitleControlHandle.
	std::lock_guard<std::mutex> lock(mControlMutex);
	return SetTrackLocked(track, format);
}

int PlayerRialtoCCManager::SetTrackLocked(const std::string &track, const CCFormat format)
{
	MW_LOG_INFO("PlayerRialtoCCManager::set track \"%s\"", track.c_str());

	mTrack       = track;	// For PlayerCCManager::GetTrack()
	mTrackFormat = format;

	if (nullptr != mSubtitleControlHandle)
	{
		// We expect 'track' to have an alphabetic prefix. If it does not,
		// add one based on 'format'.
		std::string textTrackIdentifier;
		if (!track.empty() && std::isdigit(static_cast<unsigned char>(track[0])))
		{
			if (eCLOSEDCAPTION_FORMAT_608 == format)
			{
				textTrackIdentifier = "CC";
			}
			else if (eCLOSEDCAPTION_FORMAT_708 == format)
			{
				textTrackIdentifier = "SERVICE";
			}
		}
		textTrackIdentifier += track;

		MW_LOG_INFO("PlayerRialtoCCManager::set track (modified) \"%s\"", textTrackIdentifier.c_str());

		g_object_set(mSubtitleControlHandle, "text-track-identifier", textTrackIdentifier.c_str(), NULL);
	}
	else
	{
		MW_LOG_INFO("PlayerRialtoCCManager::No current handle - track \"%s\" cached", track.c_str());
	}

	return 0;
}

/**
 *  @brief To start CC rendering
 */
void PlayerRialtoCCManager::StartRendering()
{
	MW_LOG_INFO("PlayerRialtoCCManager::unmuting");

	std::lock_guard<std::mutex> lock(mControlMutex);
	if (nullptr != mSubtitleControlHandle)
	{
		g_object_set(mSubtitleControlHandle, "mute", FALSE, NULL);
	}
	else
	{
		MW_LOG_INFO("PlayerRialtoCCManager::Failed to unmute");
	}
	return;
}

/**
 *  @brief To stop CC rendering
 */
void PlayerRialtoCCManager::StopRendering()
{
	MW_LOG_INFO("PlayerRialtoCCManager::muting");

	std::lock_guard<std::mutex> lock(mControlMutex);
	StopRenderingLocked();
	return;
}

void PlayerRialtoCCManager::StopRenderingLocked()
{
	if (nullptr != mSubtitleControlHandle)
	{
		g_object_set(mSubtitleControlHandle, "mute", TRUE, NULL);
	}
	else
	{
		MW_LOG_INFO("PlayerRialtoCCManager::Failed to mute");
	}
}

/* NOTE WELL: SetDigitalChannel() and SetAnalogChannel() should never be
** called as they are only called from the base class implementation of
** SetTrack(), which we override.
**
** However, they are declared pure virtual in the base class, so we need
** these stubs to satisfy that.
** Further, their return code is strictly an enum which is subtec-specific
** (CC_VL_OS_API_RESULT), so this should be moved from the base class to
** the subtec class.
*/

/**
 * @fn SetDigitalChannel
 *
 * @return CC_VL_OS_API_RESULT
 */
int PlayerRialtoCCManager::SetDigitalChannel(unsigned int id)
{
	MW_LOG_ERR("PlayerRialtoCCManager::Should not be called! (%u)", id);
	return 0;
}

/**
 * @fn SetAnalogChannel
 *
 * @return CC_VL_OS_API_RESULT
 */
int PlayerRialtoCCManager::SetAnalogChannel(unsigned int id)
{
	MW_LOG_ERR("PlayerRialtoCCManager::Should not be called! (%u)", id);
	return 0;
}

/**
 *  @brief Constructor
 */
PlayerRialtoCCManager::PlayerRialtoCCManager()
{
	return;
}
