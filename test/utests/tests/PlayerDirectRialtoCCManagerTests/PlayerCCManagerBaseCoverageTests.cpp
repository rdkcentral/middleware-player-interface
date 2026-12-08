/*
 * If not stated otherwise in this file or this component's license file the
 * following copyright and licenses apply:
 *
 * Copyright 2026 RDK Management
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
 * @file PlayerCCManagerBaseCoverageTests.cpp
 * @brief L1 tests for PlayerCCManagerBase default virtual methods.
 */

#include <gtest/gtest.h>
#include <memory>
#include "PlayerCCManager.h"

namespace
{
class MinimalCCManager : public PlayerCCManagerBase
{
public:
	using PlayerCCManagerBase::EnsureInitialized;
	using PlayerCCManagerBase::EnsureHALInitialized;
	using PlayerCCManagerBase::EnsureRendererCommsInitialized;
	using PlayerCCManagerBase::Initialize;
	using PlayerCCManagerBase::CheckCCHandle;
	void Release(int) override {}

protected:
	void StartRendering() override {}
	void StopRendering() override {}
	int SetDigitalChannel(unsigned int) override { return 0; }
	int SetAnalogChannel(unsigned int) override { return 0; }
};
} // namespace

TEST(PlayerCCManagerBaseCoverage, DefaultVirtuals)
{
	MinimalCCManager mgr;
	EXPECT_EQ(0, mgr.GetId());
	mgr.EnsureInitialized();
	mgr.EnsureHALInitialized();
	mgr.EnsureRendererCommsInitialized();
	EXPECT_EQ(0, mgr.Initialize(nullptr));
	EXPECT_TRUE(mgr.CheckCCHandle());
	mgr.InvalidateHandle(nullptr);
	std::vector<CCTrackInfo> tracks(1);
	mgr.updateLastTextTracks(tracks);
	EXPECT_EQ(1u, mgr.getLastTextTracks().size());
}

TEST(PlayerCCManagerBaseCoverage, DeleteThroughBasePointer)
{
	std::unique_ptr<PlayerCCManagerBase> mgr(new MinimalCCManager());
	mgr.reset();
	SUCCEED();
}
