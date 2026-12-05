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
 * @file InfraCoverageTests.cpp
 * @brief L1 tests for SocInterface default methods, MtkSocInterface and
 *        SoC overrides not covered by InfraL1Tests.
 */

#include <gtest/gtest.h>
#include <gst/gst.h>
#include <memory>
#include <vector>

#include "vendor/SocInterface.h"
#include "vendor/default/DefaultSocInterface.h"
#include "vendor/amlogic/AmlogicSocInterface.h"
#include "vendor/brcm/BrcmSocInterface.h"
#include "vendor/realtek/RealtekSocInterface.h"
#include "vendor/mtk/MtkSocInterface.h"
#include "PlayerScheduler.h"

namespace
{
/** Implements only the pure virtual methods, so the base defaults are called. */
class MinimalSoc : public SocInterface
{
public:
	void SetAudioProperty(const char *&volume, const char *&mute, bool &isSinkBinVolume) override
	{
		volume = "volume";
		mute = "mute";
		isSinkBinVolume = false;
	}
	bool SetPlaybackRate(const std::vector<GstElement *> &, GstElement *, double, GstElement *, GstElement *) override { return false; }
	bool SetRateCorrection() override { return false; }
	bool IsVideoSink(const char *) override { return false; }
	bool IsAudioSinkOrAudioDecoder(const char *) override { return false; }
	bool IsVideoDecoder(const char *) override { return false; }
	bool ConfigureAudioSink(GstElement **, GstObject *, bool) override { return false; }
	bool IsAudioOrVideoDecoder(const char *) override { return false; }
	void GetCCDecoderHandle(gpointer *, GstElement *) override {}
	void SetPlaybackFlags(gint &flags, bool) override { flags = 0; }
	bool IsVideoMaster(GstElement *) override { return false; }
};
} // namespace

class InfraCoverageTests : public ::testing::Test
{
protected:
	static void SetUpTestSuite() { gst_init(nullptr, nullptr); }
};

TEST_F(InfraCoverageTests, SocInterfaceDefaults)
{
	MinimalSoc soc;
	void *ctx = nullptr;
	soc.SvpGetContext(&ctx, 0);
	soc.SvpFreeContext(ctx);
	soc.SetVideoBufferSize(nullptr, 0);
	soc.SetSinkAsync(nullptr, FALSE);
	soc.SetFreerunThreshold(nullptr);
	soc.ConfigurePluginPriority();
	soc.SetH264Caps(nullptr);
	soc.SetHevcCaps(nullptr);
	EXPECT_FALSE(soc.UseAppSrc());
	EXPECT_TRUE(soc.UseWesterosSink());
	EXPECT_EQ(nullptr, soc.GetVideoSink(nullptr));
	EXPECT_FALSE(soc.SetPlatformPlaybackRate());
	EXPECT_FALSE(soc.ResetTrickUTC());
	EXPECT_FALSE(soc.NotifyVideoFirstFrame());
	EXPECT_FALSE(soc.RequiredElementSetup());
	EXPECT_TRUE(soc.HasFirstAudioFrameCallback());
	EXPECT_FALSE(soc.IsVideoSinkHandleErrors());
	EXPECT_FALSE(soc.IsSimulatorFirstFrame());
	EXPECT_FALSE(soc.IsSimulatorSink());
	EXPECT_FALSE(soc.ShouldTearDownForTrickplay());
	EXPECT_FALSE(soc.IsSimulatorVideoSample());
	EXPECT_FALSE(soc.ResetNewSegmentEvent());
}

TEST_F(InfraCoverageTests, MtkSocInterfaceProperties)
{
	MtkSocInterface soc;
	const char *volume = nullptr;
	const char *mute = nullptr;
	bool isSinkBinVolume = true;
	soc.SetAudioProperty(volume, mute, isSinkBinVolume);
	EXPECT_STREQ("volume", volume);
	EXPECT_STREQ("mute", mute);
	EXPECT_FALSE(isSinkBinVolume);

	EXPECT_FALSE(soc.UseAppSrc());
	EXPECT_TRUE(soc.IsSimulatorFirstFrame());
	EXPECT_TRUE(soc.IsSimulatorSink());
	EXPECT_TRUE(soc.IsSimulatorVideoSample());
	EXPECT_FALSE(soc.ShouldTearDownForTrickplay());
	EXPECT_FALSE(soc.SetRateCorrection());
	EXPECT_TRUE(soc.IsVideoMaster(nullptr));
	EXPECT_FALSE(soc.ConfigureAudioSink(nullptr, nullptr, true));
	soc.ConfigurePluginPriority();
	soc.SetH264Caps(nullptr);
	soc.SetHevcCaps(nullptr);
	gpointer handle = nullptr;
	soc.GetCCDecoderHandle(&handle, nullptr);
	EXPECT_EQ(nullptr, handle);
}

TEST_F(InfraCoverageTests, MtkSocInterfaceElementNames)
{
	MtkSocInterface soc;
	EXPECT_TRUE(soc.IsVideoSink("westerossink0"));
	EXPECT_FALSE(soc.IsVideoSink("fakesink0"));
	EXPECT_FALSE(soc.IsVideoSink(nullptr));
	EXPECT_TRUE(soc.IsVideoDecoder("westerossink0"));
	EXPECT_FALSE(soc.IsVideoDecoder(nullptr));
	EXPECT_TRUE(soc.IsAudioOrVideoDecoder("westerossink0"));
	EXPECT_FALSE(soc.IsAudioOrVideoDecoder("fakesink0"));
	EXPECT_FALSE(soc.IsAudioSinkOrAudioDecoder("mtkaudiosink0"));
}

TEST_F(InfraCoverageTests, MtkSocInterfacePlaybackFlags)
{
	MtkSocInterface soc;
	gint flags = 0;
	soc.SetPlaybackFlags(flags, false);
	EXPECT_NE(0, flags);
	soc.SetPlaybackFlags(flags, true);
	EXPECT_NE(0, flags);
}

TEST_F(InfraCoverageTests, MtkSocInterfaceGetVideoSinkNullBin)
{
	MtkSocInterface soc;
	EXPECT_EQ(nullptr, soc.GetVideoSink(nullptr));
}

TEST_F(InfraCoverageTests, MtkSocInterfaceSetPlaybackRate)
{
	MtkSocInterface soc;
	std::vector<GstElement *> sources;
	EXPECT_FALSE(soc.SetPlaybackRate(sources, nullptr, 2.0, nullptr, nullptr));

	GstElement *pipeline = gst_pipeline_new("mtk-rate");
	ASSERT_NE(nullptr, pipeline);
	// The send result depends on the GStreamer version; the event path must run without crashing.
	static_cast<void>(soc.SetPlaybackRate(sources, pipeline, 2.0, nullptr, nullptr));
	gst_object_unref(pipeline);
}

TEST_F(InfraCoverageTests, MtkSocInterfaceSetAC4Tracks)
{
	MtkSocInterface soc;
	GstElement *src = gst_element_factory_make("fakesrc", nullptr);
	ASSERT_NE(nullptr, src);
	// fakesrc has no AC4 property; the call must still return without crashing.
	soc.SetAC4Tracks(src, 1);
	gst_object_unref(src);
}

TEST_F(InfraCoverageTests, AmlogicSocInterfaceOverrides)
{
	AmlogicSocInterface soc;
	void *ctx = nullptr;
	soc.SvpGetContext(&ctx, 0);
	soc.SvpFreeContext(ctx);
	soc.ConfigureAcceptCaps(nullptr, nullptr);
	EXPECT_TRUE(soc.IsTransformCapsRequired());
	EXPECT_TRUE(soc.IsDecryptRequired());
	EXPECT_FALSE(soc.IsVideoMaster(nullptr));
}

TEST_F(InfraCoverageTests, RealtekSocInterfaceOverrides)
{
	RealtekSocInterface soc;
	soc.DiscoverVideoDecoderProperties(nullptr);
	soc.DiscoverVideoSinkProperties(nullptr);
	EXPECT_TRUE(soc.IsVideoMaster(nullptr));
}

TEST_F(InfraCoverageTests, BrcmSocInterfaceConfigureAudioSink)
{
	BrcmSocInterface soc;
	EXPECT_TRUE(soc.IsVideoMaster(nullptr));

	GstElement *audioSink = nullptr;
	GstElement *brcmSink = gst_element_factory_make("fakesink", "brcmaudiosink0");
	ASSERT_NE(nullptr, brcmSink);
	EXPECT_TRUE(soc.ConfigureAudioSink(&audioSink, GST_OBJECT(brcmSink), true));
	EXPECT_EQ(brcmSink, audioSink);
	gst_object_unref(audioSink);

	GstElement *other = gst_element_factory_make("fakesink", "othersink0");
	ASSERT_NE(nullptr, other);
	GstElement *unchanged = nullptr;
	EXPECT_FALSE(soc.ConfigureAudioSink(&unchanged, GST_OBJECT(other), false));
	EXPECT_EQ(nullptr, unchanged);
	gst_object_unref(other);
	gst_object_unref(brcmSink);
}

TEST_F(InfraCoverageTests, DefaultSocInterfaceIsSimulatorSink)
{
	DefaultSocInterface soc;
#if defined(UBUNTU)
	EXPECT_TRUE(soc.IsSimulatorSink());
#else
	EXPECT_FALSE(soc.IsSimulatorSink());
#endif
}

TEST_F(InfraCoverageTests, PlayerSchedulerDeleteThroughPointer)
{
	std::unique_ptr<PlayerScheduler> scheduler(new PlayerScheduler());
	scheduler.reset();
	SUCCEED();
}

