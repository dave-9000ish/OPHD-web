#include <libOPHD/RandomNumberGenerator.h>

#include <gtest/gtest.h>


TEST(RandomNumberGenerator, IntType)
{
	EXPECT_EQ(0, randomNumber.generate(0, 0));
	EXPECT_EQ(1, randomNumber.generate(1, 1));
}


TEST(RandomNumberGenerator, FloatType)
{
	EXPECT_EQ(0.0f, randomNumber.generate(0.0f, 0.0f));
	EXPECT_EQ(1.0f, randomNumber.generate(1.0f, 1.0f));
}


TEST(RandomNumberGenerator, SeedProducesDeterministicSequence)
{
	RandomNumberGenerator first(12345u);
	RandomNumberGenerator second(12345u);
	for (int i = 0; i < 10; ++i)
	{
		EXPECT_EQ(first.generate(0, 10000), second.generate(0, 10000));
		EXPECT_FLOAT_EQ(first.generate(0.0f, 1.0f), second.generate(0.0f, 1.0f));
	}

	randomNumber.seed(67890u);
	const int a = randomNumber.generate(0, 1000000);
	const float b = randomNumber.generate(0.0f, 1.0f);

	randomNumber.seed(67890u);
	EXPECT_EQ(a, randomNumber.generate(0, 1000000));
	EXPECT_FLOAT_EQ(b, randomNumber.generate(0.0f, 1.0f));
}
