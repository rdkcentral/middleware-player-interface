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
 * @file DrmCoverageTests.cpp
 * @brief L1 tests for DrmHelper/DrmSession base defaults and AesDec callback registration.
 */

#include <algorithm>
#include <gtest/gtest.h>
#include <memory>
#include "DrmHelper.h"
#include "DrmSession.h"
#include "aes/Aes.h"
#include "VanillaDrmHelper.h"
#include "VerimatrixHelper.h"
#include "ClearKeyHelper.h"
#include "PlayReadyHelper.h"
#include "WidevineDrmHelper.h"
#include "DrmCallbacks.h"
#include "DrmMemorySystem.h"
#include "HlsOcdmBridge.h"
#include "ClearKeyDrmSession.h"
#include "PlayerHlsDrmSessionInterfaceBase.h"
#include "DrmConstants.h"

namespace
{
class MinimalDrmHelper : public DrmHelper
{
public:
	explicit MinimalDrmHelper(const DrmInfo &info) : DrmHelper(info) {}
	const std::string &ocdmSystemId() const override { return mId; }
	void createInitData(std::vector<uint8_t> &) const override {}
	bool parsePssh(const uint8_t *, uint32_t) override { return false; }
	bool isClearDecrypt() const override { return false; }
	void getKey(std::vector<uint8_t> &) const override {}
	void generateLicenseRequest(const ChallengeInfo &, LicenseRequest &) const override {}

private:
	std::string mId{"minimal"};
};

class MinimalDrmSession : public DrmSession
{
public:
	MinimalDrmSession() : DrmSession("org.test.minimal") {}
	void generateDRMSession(const uint8_t *, uint32_t, std::string &) override {}
	DrmData *generateKeyRequest(string &, uint32_t) override { return nullptr; }
	int processDRMKey(DrmData *, uint32_t) override { return -1; }
	KeyState getState() override { return KEY_INIT; }
	void clearDecryptContext() override {}
};
class MinimalDrmCallbacks : public DrmCallbacks
{
public:
	void Individualization(const std::string &) override {}
	void LicenseRenewal(DrmHelperPtr, void *) override {}
};

class MinimalMemorySystem : public DRMMemorySystem
{
public:
	bool encode(const uint8_t *, uint32_t, std::vector<uint8_t> &) override { return false; }
	bool decode(const uint8_t *, uint32_t, uint8_t *, uint32_t) override { return false; }
};
} // namespace

TEST(DrmCoverageTests, DrmHelperBaseDefaults)
{
	DrmInfo info;
	info.systemUUID = "uuid-1";
	info.bDecryptClearSamplesRequired = true;
	std::unique_ptr<DrmHelper> helper(new MinimalDrmHelper(info));
	EXPECT_EQ(0, helper->getDrmCodecType());
	EXPECT_EQ("uuid-1", helper->getUuid());
	EXPECT_TRUE(helper->isDecryptClearSamplesRequired());
	helper->cancelDrmSession();
	EXPECT_FALSE(helper->canCancelDrmSession());
	EXPECT_TRUE(helper->friendlyName().empty());
	helper->setOutputProtectionFlag(true);
}

TEST(DrmCoverageTests, DrmSessionBaseDefaults)
{
	std::unique_ptr<DrmSession> session(new MinimalDrmSession());
	EXPECT_TRUE(session->getUsableKeys().empty());
	EXPECT_EQ(-1, session->getMediaKeySessionId());
	session->setKeyId({1, 2, 3});
	session->setOutputProtection(true);
	session->setSecManagerSession(session->getSecManagerSession());
	EXPECT_EQ("org.test.minimal", session->getKeySystem());
	EXPECT_EQ(-1, session->decrypt(static_cast<GstBuffer *>(nullptr), nullptr, nullptr, 0, nullptr, nullptr));
	uint8_t *opaque = nullptr;
	EXPECT_EQ(-1, session->decrypt(static_cast<const uint8_t *>(nullptr), 0, nullptr, 0, &opaque));
}

TEST(DrmCoverageTests, DrmSessionAcquireReleaseAndDestroy)
{
	std::unique_ptr<DrmSession> session(new MinimalDrmSession());
	EXPECT_TRUE(session->AcquireForUse());
	session->ReleaseAfterUse();
	session->PrepareForDestruction(10);
	EXPECT_FALSE(session->AcquireForUse());
}

TEST(DrmCoverageTests, AesDecRegisterCallbacks)
{
	AesDec aes;
	int drmFailure = 0;
	int curlInstance = 0;
	int bucketType = 0;
	bool accessKeyCalled = false;
	int initCurlInstance = 0;

	aes.RegisterNotifyDrmErrorCb([&](int failure) { drmFailure = failure; });
	aes.RegisterTerminateCurlInstanceCb([&](int instance) { curlInstance = instance; });
	aes.RegisterProfileUpdateCb([&](bool, int bucket) { bucketType = bucket; });
	aes.RegisterGetAccessKeyCb([&](std::string &, std::string &, int &, double &, unsigned int, bool &, int &, char **) { accessKeyCalled = true; });
	aes.RegisterGetCurlInitCb([&](int &instance) { instance = 7; });

	ASSERT_TRUE(aes.NotifyDrmErrorCb);
	ASSERT_TRUE(aes.TerminateCurlInstanceCb);
	ASSERT_TRUE(aes.ProfileUpdateDrmDecrypt);
	ASSERT_TRUE(aes.GetAccessKeyCb);
	ASSERT_TRUE(aes.GetCurlInitCb);

	aes.NotifyDrmErrorCb(3);
	aes.TerminateCurlInstanceCb(4);
	aes.ProfileUpdateDrmDecrypt(true, 5);
	std::string keyUri;
	std::string effectiveUrl;
	int httpError = 0;
	double downloadTime = 0;
	bool status = false;
	int reason = 0;
	char *ptr = nullptr;
	aes.GetAccessKeyCb(keyUri, effectiveUrl, httpError, downloadTime, 0, status, reason, &ptr);
	aes.GetCurlInitCb(initCurlInstance);

	EXPECT_EQ(3, drmFailure);
	EXPECT_EQ(4, curlInstance);
	EXPECT_EQ(5, bucketType);
	EXPECT_TRUE(accessKeyCalled);
	EXPECT_EQ(7, initCurlInstance);
}

TEST(DrmCoverageTests, VanillaDrmHelperDefaults)
{
	VanillaDrmHelper helper;
	std::vector<uint8_t> data;
	helper.createInitData(data);
	static_cast<void>(helper.isClearDecrypt());
	helper.getKey(data);
}

TEST(DrmCoverageTests, VerimatrixHelperFactory)
{
	// The factory constructor registers itself with the process-wide DrmHelperEngine and
	// never unregisters, so it must live for the whole test run.
	static VerimatrixHelperFactory verimatrixFactory;
	const DrmHelperFactory &factory = verimatrixFactory;
	DrmInfo info;
	info.mediaFormat = eMEDIAFORMAT_DASH;
	EXPECT_FALSE(factory.isDRM(info));
	EXPECT_EQ(nullptr, factory.createHelper(info));
	std::vector<std::string> ids;
	factory.appendSystemId(ids);
	ASSERT_EQ(1u, ids.size());
	EXPECT_EQ(VERIMATRIX_UUID, ids[0]);
	info.systemUUID = ids[0];
	EXPECT_TRUE(factory.isDRM(info));
	EXPECT_NE(nullptr, std::dynamic_pointer_cast<VerimatrixHelper>(factory.createHelper(info)));
	info.mediaFormat = eMEDIAFORMAT_PROGRESSIVE;
	EXPECT_FALSE(factory.isDRM(info));
}

TEST(DrmCoverageTests, HelpersDestroyedAsCompleteObjects)
{
	DrmInfo info;
	EXPECT_NE(nullptr, std::make_shared<ClearKeyHelper>(info));
	EXPECT_NE(nullptr, std::make_shared<PlayReadyHelper>(info));
	EXPECT_NE(nullptr, std::make_shared<WidevineDrmHelper>(info));
	EXPECT_NE(nullptr, std::make_shared<VerimatrixHelper>(info));
}

TEST(DrmCoverageTests, DrmCallbacksAndMemorySystemDefaults)
{
	std::unique_ptr<DrmCallbacks> callbacks(new MinimalDrmCallbacks());
	callbacks->DrmSessionError(nullptr, "error");
	callbacks.reset();
	std::unique_ptr<DRMMemorySystem> memory(new MinimalMemorySystem());
	memory->terminateEarly();
	memory.reset();
}


TEST(DrmCoverageTests, HelpersDeletedThroughBasePointer)
{
	DrmInfo info;
	std::unique_ptr<DrmHelper> helper(new ClearKeyHelper(info));
	helper.reset(new PlayReadyHelper(info));
	helper.reset(new WidevineDrmHelper(info));
	helper.reset(new VerimatrixHelper(info));
	helper.reset();
	SUCCEED();
}

TEST(DrmCoverageTests, HlsOcdmBridgeSetDecryptInfoAndRelease)
{
	MinimalDrmSession session;
	HlsOcdmBridge bridge(&session);
	DrmInfo info;
	EXPECT_EQ(eDRM_ERROR, bridge.SetDecryptInfo(&info, 0));
	bridge.Release();
}

TEST(DrmCoverageTests, ClearKeySessionDeletedThroughBasePointer)
{
	std::unique_ptr<DrmSession> session(new ClearKeySession());
	session.reset();
	SUCCEED();
}

TEST(DrmCoverageTests, HlsDrmSessionInterfaceBaseDefaults)
{
	std::unique_ptr<PlayerHlsDrmSessionInterfaceBase> base(new PlayerHlsDrmSessionInterfaceBase());
	DrmInfo info;
	EXPECT_FALSE(base->isDrmSupported(info));
}
