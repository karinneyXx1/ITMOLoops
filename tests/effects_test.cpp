#include "effects.h"
#include <cmath>
#include <gtest/gtest.h>
#include <vector>

using namespace itmoloops::effects;

TEST(GainEffectTest, AmplifiesCorrectly) {
  std::vector<float> samples = {1.0f, -0.5f, 0.25f};
  GainEffect g(2.0f);
  g.Apply(samples);
  EXPECT_FLOAT_EQ(samples[0], 2.0f);
  EXPECT_FLOAT_EQ(samples[1], -1.0f);
  EXPECT_FLOAT_EQ(samples[2], 0.5f);
}

TEST(GainEffectTest, IdentityGainDoesNothing) {
  std::vector<float> samples = {0.1f, 0.2f, 0.3f};
  GainEffect g(1.0f);
  g.Apply(samples);
  EXPECT_FLOAT_EQ(samples[0], 0.1f);
  EXPECT_FLOAT_EQ(samples[1], 0.2f);
  EXPECT_FLOAT_EQ(samples[2], 0.3f);
}

TEST(EchoEffectTest, AddsDelayedCopy) {
  int sr = 10;
  float delay = 0.1f;
  float decay = 0.5f;
  EchoEffect e(delay, decay, sr);
  std::vector<float> samples = {1.0f, 0.0f, 0.0f};
  e.Apply(samples);
  EXPECT_FLOAT_EQ(samples[0], 1.0f);
  EXPECT_FLOAT_EQ(samples[1], 0.5f);
  EXPECT_FLOAT_EQ(samples[2], 0.0f);
}

TEST(EchoEffectTest, DoesNothingIfDecayZero) {
  EchoEffect e(0.1f, 0.0f, 10);
  std::vector<float> s = {1, 2, 3};
  e.Apply(s);
  EXPECT_FLOAT_EQ(s[0], 1);
  EXPECT_FLOAT_EQ(s[1], 2);
  EXPECT_FLOAT_EQ(s[2], 3);
}

TEST(TremoloEffectTest, NoEffectWhenDepthZero) {
  TremoloEffect t(5.0f, 0.0f, 1000);
  std::vector<float> s = {0.1f, 0.2f, 0.3f};
  t.Apply(s);
  EXPECT_FLOAT_EQ(s[0], 0.1f);
  EXPECT_FLOAT_EQ(s[1], 0.2f);
  EXPECT_FLOAT_EQ(s[2], 0.3f);
}

TEST(TremoloEffectTest, ModulatesSignal) {
  TremoloEffect t(1.0f, 1.0f, 4);
  std::vector<float> s = {1.0f, 1.0f, 1.0f, 1.0f};
  t.Apply(s);
  EXPECT_NEAR(s[0], 0.0f, 1e-6);
  EXPECT_NEAR(s[1], 1.0f, 1e-6);
  EXPECT_NEAR(s[2], 0.0f, 1e-6);
  EXPECT_NEAR(s[3], -1.0f, 1e-6);
}