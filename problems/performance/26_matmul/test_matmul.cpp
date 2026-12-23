#include "matmul.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <vector>

namespace {

using Mat = std::vector<double>;

Mat Random(std::size_t n, unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> d(-1.0, 1.0);
    Mat m(n * n);
    for (auto& x : m) x = d(rng);
    return m;
}

Mat Reference(std::size_t n, const Mat& A, const Mat& B) {
    Mat C(n * n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) {
            long double s = 0;
            for (std::size_t k = 0; k < n; ++k) s += static_cast<long double>(A[i * n + k]) * B[k * n + j];
            C[i * n + j] = static_cast<double>(s);
        }
    return C;
}

// Summation order differs between loop orders, so compare with a tolerance
// that scales with n (each element is a sum of n products of values in [-1, 1]).
::testing::AssertionResult Near(std::size_t n, const Mat& got, const Mat& want) {
    const double tol = 1e-13 * static_cast<double>(n) + 1e-15;
    for (std::size_t i = 0; i < n * n; ++i)
        if (!(std::fabs(got[i] - want[i]) <= tol))
            return ::testing::AssertionFailure() << "element (" << i / n << "," << i % n << "): got " << got[i]
                                                 << ", want " << want[i];
    return ::testing::AssertionSuccess();
}

const std::size_t kSizes[] = {1, 2, 3, 7, 16, 33, 64, 100};
const std::size_t kTiles[] = {1, 2, 3, 8, 16, 32, 64, 200};

}  // namespace

TEST(Matmul, IjkAndIkjMatchReference) {
    for (std::size_t n : kSizes) {
        const Mat A = Random(n, 1), B = Random(n, 2), want = Reference(n, A, B);
        Mat C(n * n, 123.0);  // garbage: the result must overwrite C, not add to it
        matmul_ijk(n, A.data(), B.data(), C.data());
        EXPECT_TRUE(Near(n, C, want)) << "ijk n=" << n;
        std::fill(C.begin(), C.end(), 123.0);
        matmul_ikj(n, A.data(), B.data(), C.data());
        EXPECT_TRUE(Near(n, C, want)) << "ikj n=" << n;
    }
}

TEST(Matmul, BlockedEveryTile) {
    for (std::size_t n : kSizes) {
        const Mat A = Random(n, 3), B = Random(n, 4), want = Reference(n, A, B);
        for (std::size_t tile : kTiles) {
            Mat C(n * n, -7.0);
            matmul_blocked(n, tile, A.data(), B.data(), C.data());
            ASSERT_TRUE(Near(n, C, want)) << "n=" << n << " tile=" << tile;
        }
    }
}

TEST(Matmul, IdentityIsExact) {
    const std::size_t n = 37;
    const Mat A = Random(n, 5);
    Mat I(n * n, 0.0), C(n * n, 1.0);
    for (std::size_t i = 0; i < n; ++i) I[i * n + i] = 1.0;
    matmul_blocked(n, 8, A.data(), I.data(), C.data());
    EXPECT_EQ(C, A) << "A * I must be exactly A";
    matmul_blocked(n, 8, I.data(), A.data(), C.data());
    EXPECT_EQ(C, A) << "I * A must be exactly A";
}

TEST(Transpose, NaiveAndBlockedEveryTile) {
    for (std::size_t n : {1, 2, 3, 7, 16, 33, 64, 100, 257}) {
        const Mat M = Random(n, 6);
        Mat want(n * n);
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j) want[j * n + i] = M[i * n + j];
        Mat T(n * n, 0.0);
        transpose_naive(n, M.data(), T.data());
        ASSERT_EQ(T, want) << "naive n=" << n;
        for (std::size_t tile : kTiles) {
            std::fill(T.begin(), T.end(), 0.0);
            transpose_blocked(n, tile, M.data(), T.data());
            ASSERT_EQ(T, want) << "n=" << n << " tile=" << tile;
        }
    }
}
