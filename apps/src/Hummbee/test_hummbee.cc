// # Copyright (C) 2021, 2026
// # Associated Universities, Inc. Washington DC, USA.
// #
// # This library is free software; you can redistribute it and/or modify it
// # under the terms of the GNU Library General Public License as published by
// # the Free Software Foundation; either version 2 of the License, or (at your
// # option) any later version.
// #
// # This library is distributed in the hope that it will be useful, but WITHOUT
// # ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
// # FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Library General Public
// # License for more details.is
// #
// # You should have received a copy of the GNU Library General Public License
// # along with this library; if not, write to the Free Software Foundation,
// # Inc., 675 Massachusetts Ave, Cambridge, MA 02139, USA.
// #
// # Correspondence concerning this should be addressed as follows:
// #        Postal address: National Radio Astronomy Observatory
// #                        1003 Lopezville Road,
// #                        Socorro, NM - 87801, USA
// #
// # $Id$
#include <Hummbee/hummbee.h>
#include <casacore/casa/Arrays/ArrayMath.h>
#include <casacore/images/Images/ImageInterface.h>
#include <synthesis/MeasurementEquations/MTAspMatrixCleaner.h>
#include <gtest/gtest.h>
#include <tests/test_utils.h>
#include <tests/test_utils.h>
#include <libracore/LibracoreUtils.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <system_error>

using namespace std;
using namespace std::filesystem;
using namespace libracore::utils;

namespace test{
  const path goldDir = current_path() / "gold_standard";

  // Some basic functions to perform operations that we will use over and over

  // bool directoryExists(const std::string& path) {
    // std::filesystem::path dir(path);
    // return std::filesystem::is_directory(dir);
  // }
  // bool create_directory(const std::filesystem::path& path) {
    // return std::filesystem::create_directory(path);
  // }
  // bool remove_directory(const std::filesystem::path& path) {
    // return std::filesystem::remove_all(path);
  // }

// UIFactory and UIThrow must run before any Hummbee() call -- parafeed's
// argv strings must be mutable (strtok writes into them).
TEST(HummbeeTest, UIFactory) {
  // The Factory Settings.
  int argc = 2;
  char arg0[] = "./hummbee";
  char arg1[] = "help=noprompt";
  char* argv[] = {arg0, arg1};

  std::string imageName, modelImageName, deconvolver="hogbom", specmode="mfs";
  bool restartUI=false;
  std::vector<float> scales;
  float largestscale = -1;
  float fusedthreshold = 0;
  int nterms=1;
  float gain=0.1;
  float threshold=0.0;
  float nsigma=0.0;
  int cycleniter=-1;
  float cyclefactor=1.0;
  std::vector<std::string> mask;
  bool interactive = false;
  bool doPBCorr = false;
  std::string imagingMode;

  UI(restartUI, argc, (char **)argv, interactive,
     imageName, modelImageName,
     deconvolver,
     scales,
     largestscale, fusedthreshold,
     nterms,
     gain, threshold,
     nsigma,
     cycleniter, cyclefactor,
     mask, specmode,
     doPBCorr,
     imagingMode);

  EXPECT_EQ(deconvolver, "hogbom");
  EXPECT_EQ(specmode, "mfs");
  EXPECT_FLOAT_EQ(gain, 0.1f);
  EXPECT_EQ(cycleniter, -1);
  EXPECT_FLOAT_EQ(nsigma, 0.0f);
}

TEST(HummbeeTest, UIThrow) {
  // nsigma > 0 with no .pb file triggers a fatal error
  int argc = 3;
  char arg0[] = "./hummbee";
  char arg1[] = "help=noprompt";
  char arg2[] = "nsigma=1.0";
  char* argv[] = {arg0, arg1, arg2};

  std::string imageName="test", modelImageName, deconvolver="hogbom", specmode="mfs";
  bool restartUI=false;
  std::vector<float> scales;
  float largestscale = -1;
  float fusedthreshold = 0;
  int nterms=1;
  float gain=0.1;
  float threshold=0.0;
  float nsigma=1.0;
  int cycleniter=-1;
  float cyclefactor=1.0;
  std::vector<std::string> mask;
  bool interactive = false;
  bool doPBCorr = false;
  std::string imagingMode;

  try {
    UI(restartUI, argc, (char **)argv, interactive,
       imageName, modelImageName,
       deconvolver,
       scales,
       largestscale, fusedthreshold,
       nterms,
       gain, threshold,
       nsigma,
       cycleniter, cyclefactor,
       mask, specmode,
       doPBCorr,
       imagingMode);
    FAIL() << "Expected an exception to be thrown";
  }
  catch (const std::exception& e) {
    std::cout << "Caught exception: " << typeid(e).name() << " - " << e.what() << std::endl;
    SUCCEED();
  }
  catch (...) {
    std::cout << "Caught unknown exception type" << std::endl;
    SUCCEED();
  }
}

TEST(HummbeeTest, CheckGoldStandardDirectory) {
  EXPECT_TRUE(libracore::utils::directoryExists(goldDir));
  }

TEST(HummbeeTest, AppLevelCubeAsp) {
  // Get the test name
  std::string testName = ::testing::UnitTest::GetInstance()->current_test_info()->name();

  // Create a unique directory for this test case
  path testDir = current_path() / testName;

  // create test dir 
  std::filesystem::create_directory(testDir);

    copy(goldDir/"unittest_hummbee.pb", testDir/"unittest_hummbee.pb", copy_options::recursive);
    copy(goldDir/"unittest_hummbee.psf", testDir/"unittest_hummbee.psf", copy_options::recursive);
    copy(goldDir/"unittest_hummbee.residual", testDir/"unittest_hummbee.residual", copy_options::recursive);
    copy(goldDir/"unittest_hummbee.sumwt", testDir/"unittest_hummbee.sumwt", copy_options::recursive);


  // Set the current working directory to the test directory
  current_path(testDir);

  // Check that the return value is true
  std::string imageName = "unittest_hummbee";
  std::string modelImageName = "unittest_hummbee.image";
  std::string deconvolver="asp", specmode="cube";
  std::vector<float> scales;
  float largestscale = -1;
  float fusedthreshold = 0;
  int nterms=1;
  float gain=0.1;
  float threshold=1e-4;
  float nsigma=1.5;
  int cycleniter=10;
  float cyclefactor=1.0;
  std::vector<std::string> mask;
  mask.resize(1);
  mask[0] ="circle[[256pix,290pix],140pix]";
  bool doPBCorr = false;
  std::string imagingMode="deconvolve";

  HBReturnType hbr = Hummbee(imageName, modelImageName,
                 deconvolver,
                 scales,
                 largestscale, fusedthreshold,
                 nterms,
                 gain, threshold,
                 nsigma,
                 cycleniter, cyclefactor,
                 mask, specmode,
                 doPBCorr,
                 imagingMode
                 );
	
  PagedImage<Float> modelimage("unittest_hummbee.model");

  float tol = 0.1;
  float goldPeakRes = 4.98845;
  EXPECT_NEAR(hbr.at(HB_PEAK_RESIDUAL), goldPeakRes, tol);

  float goldValchan0 = 0.0442593;
  float goldValchan2 = 0.0384871;
  EXPECT_NEAR(modelimage(IPosition(4,275,330,0,0)), goldValchan0, tol);
  EXPECT_NEAR(modelimage(IPosition(4,275,330,0,2)), goldValchan2, tol);

  PagedImage<Float> resimage("unittest_hummbee.residual");
  float resGoldValchan0 = 4.614268;
  float resGoldValchan2 = 1.797757;
  EXPECT_NEAR(resimage(IPosition(4,275,330,0,0)), resGoldValchan0, tol);
  EXPECT_NEAR(resimage(IPosition(4,275,330,0,2)), resGoldValchan2, tol);

  /*remove_all(current_path()/"unittest_hummbee.pb");
  remove_all(current_path()/"unittest_hummbee.psf");
  remove_all(current_path()/"unittest_hummbee.residual");
  //remove_all(current_path()/"unittest_hummbee.sumwt");
  remove_all(current_path()/"unittest_hummbee.model");
  remove_all(current_path()/"unittest_hummbee.mask");*/
 
  // Set the current working directory back to the parent dir
  current_path(testDir.parent_path());

  libracore::utils::remove_directory(testDir);
}

TEST(HummbeeTest,  AppLevelMfsAsp) {

  // Get the test name
  std::string testName = ::testing::UnitTest::GetInstance()->current_test_info()->name();

  // Create a unique directory for this test case
  path testDir = current_path() / testName;

  // create test dir 
  std::filesystem::create_directory(testDir);

    copy(goldDir/"unittest_hummbee_mfs_revE.psf", testDir/"unittest_hummbee_mfs_revE.psf", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE.residual", testDir/"unittest_hummbee_mfs_revE.residual", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE.sumwt", testDir/"unittest_hummbee_mfs_revE.sumwt", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE.weight", testDir/"unittest_hummbee_mfs_revE.weight", copy_options::recursive);


  // Set the current working directory to the test directory
  current_path(testDir);

   // Check that the return value is true
  std::string imageName = "unittest_hummbee_mfs_revE";
  std::string modelImageName = "unittest_hummbee_mfs_revE.image";
  std::string deconvolver="asp", specmode="mfs";
  std::vector<float> scales;
  float largestscale = -1;
  float fusedthreshold = 0.007;
  int nterms=1;
  float gain=0.2;
  float threshold=2.6e-07;
  float nsigma=0.0;
  int cycleniter=3;
  float cyclefactor=1.0;
  std::vector<std::string> mask;
  mask.resize(3);
  mask[0] = "box[[890pix,1478pix],[1908pix,2131pix]]";
  mask[1] = "box[[1794pix,1828pix],[2225pix,2232pix]]";
  mask[2] = "box[[2077pix,1989pix],[3270pix,2616pix]]";
  bool doPBCorr = false;
  std::string imagingMode="deconvolve";

  HBReturnType hbr = Hummbee(imageName, modelImageName,
                 deconvolver,
                 scales,
                 largestscale, fusedthreshold,
                 nterms,
                 gain, threshold,
                 nsigma,
                 cycleniter, cyclefactor,
                 mask, specmode,
                 doPBCorr,
                 imagingMode
                 );

  PagedImage<Float> modelimage("unittest_hummbee_mfs_revE.model");

  float tol = 0.1;
  float goldPeakRes = 26.0554;
  EXPECT_NEAR(hbr.at(HB_PEAK_RESIDUAL), goldPeakRes, tol);

  float goldValLoc0 = 0.000332008;
  float goldValLoc1 = 0.000176319;
  EXPECT_NEAR(modelimage(IPosition(4,1072,1639,0,0)), goldValLoc0, tol);
  EXPECT_NEAR(modelimage(IPosition(4,3072,2406,0,0)), goldValLoc1, tol);

  /*remove_all(current_path()/"unittest_hummbee_mfs_revE.psf");
  remove_all(current_path()/"unittest_hummbee_mfs_revE.residual");
  remove_all(current_path()/"unittest_hummbee_mfs_revE.model");
  remove_all(current_path()/"unittest_hummbee_mfs_revE.mask");
  remove_all(current_path()/"unittest_hummbee_mfs_revE.weight");*/

  // Set the current working directory back to the parent dir
  current_path(testDir.parent_path());

  libracore::utils::remove_directory(testDir);

}


TEST(HummbeeTest,  AppLevelWAsp) {

  // Get the test name
  std::string testName = ::testing::UnitTest::GetInstance()->current_test_info()->name();

  // Create a unique directory for this test case
  path testDir = current_path() / testName;

  // create test dir 
  std::filesystem::create_directory(testDir);

  copy(goldDir/"wasp_jet.psf.tt0", testDir/"wasp_jet.psf.tt0", copy_options::recursive);
  copy(goldDir/"wasp_jet.psf.tt1", testDir/"wasp_jet.psf.tt1", copy_options::recursive);
  copy(goldDir/"wasp_jet.psf.tt2", testDir/"wasp_jet.psf.tt2", copy_options::recursive);
  copy(goldDir/"wasp_jet.psf.tt3", testDir/"wasp_jet.psf.tt3", copy_options::recursive);
  copy(goldDir/"wasp_jet.psf.tt4", testDir/"wasp_jet.psf.tt4", copy_options::recursive);
  copy(goldDir/"wasp_jet.residual.tt0", testDir/"wasp_jet.residual.tt0", copy_options::recursive);
  copy(goldDir/"wasp_jet.residual.tt1", testDir/"wasp_jet.residual.tt1", copy_options::recursive);
  copy(goldDir/"wasp_jet.residual.tt2", testDir/"wasp_jet.residual.tt2", copy_options::recursive);
  copy(goldDir/"wasp_jet.sumwt.tt0", testDir/"wasp_jet.sumwt.tt0", copy_options::recursive);
  copy(goldDir/"wasp_jet.sumwt.tt1", testDir/"wasp_jet.sumwt.tt1", copy_options::recursive);
  copy(goldDir/"wasp_jet.sumwt.tt2", testDir/"wasp_jet.sumwt.tt2", copy_options::recursive);
  copy(goldDir/"wasp_jet.sumwt.tt3", testDir/"wasp_jet.sumwt.tt3", copy_options::recursive);
  copy(goldDir/"wasp_jet.sumwt.tt4", testDir/"wasp_jet.sumwt.tt4", copy_options::recursive);


  // Set the current working directory to the test directory
  current_path(testDir);

   // Check that the return value is true
  std::string imageName = "wasp_jet";
  std::string modelImageName = "wasp_jet.image";
  std::string deconvolver="asp", specmode="mfs";
  std::vector<float> scales;
  float largestscale = 5;
  float fusedthreshold = 0.05;
  int nterms=3;
  float gain=0.6;
  float threshold=0.2;
  float nsigma=0.0;
  int cycleniter=3;
  float cyclefactor=1.0;
  bool doPBCorr = false;
  std::vector<std::string> mask;
  std::string imagingMode="deconvolve";

  HBReturnType hbr = Hummbee(imageName, modelImageName,
                 deconvolver,
                 scales,
                 largestscale, fusedthreshold,
                 nterms,
                 gain, threshold,
                 nsigma,
                 cycleniter, cyclefactor,
                 mask, specmode,
                 doPBCorr,
                 imagingMode
                 );

  PagedImage<Float> modelimage("wasp_jet.model.tt0");

  float tol = 0.05;
  float goldPeakRes = 2.43175;
  EXPECT_NEAR(hbr.at(HB_PEAK_RESIDUAL), goldPeakRes, tol);

  float goldValLoc0 = 0.000633522;
  EXPECT_NEAR(modelimage(IPosition(4,254,331,0,0)), goldValLoc0, tol);
  

  // Set the current working directory back to the parent dir
  current_path(testDir.parent_path());

  remove_directory(testDir);
}


namespace {

using casa::MTAspMatrixCleaner;
using casacore::Float;
using casacore::Int;
using casacore::IPosition;
using casacore::Matrix;
using casacore::Quantity;
namespace fs = std::filesystem;

constexpr Int nterms = 2;
constexpr std::array<Float, 2 * nterms - 1> hessian{1.0f, 0.2f, 0.5f};
constexpr std::array<Float, nterms> flux{0.8f, 0.3f};
constexpr std::array<Float, nterms> dirtyPeak{
    hessian[0] * flux[0] + hessian[1] * flux[1],
    hessian[1] * flux[0] + hessian[2] * flux[1],
};
constexpr Float tolerance = 2e-5f;

Matrix<Float> pointResponse(const IPosition& shape, const IPosition& center)
{
    Matrix<Float> response(shape, 0.0f);
    response(center - 1, center + 1) = 0.5f;
    response(center) = 1.0f;
    return response;
}

class WAspAlignmentTest : public ::testing::TestWithParam<IPosition> {
protected:
    const IPosition source_ = IPosition(2, 12, 21);

    void SetUp() override
    {
        // WAsp reads and writes state.txt in the working directory.
        originalDirectory_ = fs::current_path();
        auto name = (fs::temp_directory_path() / "libra-wasp-alignment-XXXXXX").string();
        const char* directory = ::mkdtemp(name.data());
        ASSERT_NE(directory, nullptr);
        testDirectory_ = directory;
        fs::current_path(testDirectory_);
    }

    void TearDown() override
    {
        if (testDirectory_.empty()) {
            return;
        }
        fs::current_path(originalDirectory_);
        std::error_code error;
        fs::remove_all(testDirectory_, error);
        EXPECT_FALSE(error) << error.message();
    }

    void initializeCleaner(MTAspMatrixCleaner& cleaner, const Matrix<Float>& response)
    {
        const IPosition shape = response.shape();
        const Matrix<Float> beam = pointResponse(shape, shape / 2);
        ASSERT_TRUE(cleaner.setNTaylorTerms(nterms));
        ASSERT_EQ(cleaner.allocateMemory(shape[0], shape[1]), 0);

        for (Int term = 0; term < 2 * nterms - 1; ++term) {
            Matrix<Float> psf(hessian[term] * beam);
            ASSERT_TRUE(cleaner.setMTPsf(term, psf));
        }

        cleaner.setPsfWidth(1.0f);
        cleaner.setUserLargestScale(1);
        cleaner.setInitScaleXfrs(1.0f);

        for (Int term = 0; term < nterms; ++term) {
            Matrix<Float> residual(dirtyPeak[term] * response);
            ASSERT_TRUE(cleaner.setResidual(term, residual));
            Matrix<Float> model(shape, 0.0f);
            ASSERT_TRUE(cleaner.setModel(term, model));
        }
    }

private:
    fs::path originalDirectory_;
    fs::path testDirectory_;
};

TEST_P(WAspAlignmentTest, MinorCycleKeepsPointSourceAtItsPixel)
{
    const IPosition shape = GetParam();
    const Matrix<Float> response = pointResponse(shape, source_);
    MTAspMatrixCleaner cleaner;
    ASSERT_NO_FATAL_FAILURE(initializeCleaner(cleaner, response));

    Matrix<Float> mask(shape, 0.0f);
    mask(source_) = 1.0f;
    cleaner.ignoreCenterBox(true);
    ASSERT_TRUE(cleaner.setInitScaleMasks(mask));

    // Select a point component so one iteration has a known solution.
    constexpr Float gain = 0.1f;
    ASSERT_TRUE(cleaner.setaspcontrol(1, gain, Quantity(0.01, "Jy"), Quantity(0.0, "%")));
    cleaner.setFusedThreshold(1.0f);
    auto scales = cleaner.getActiveSetAspen(dirtyPeak[0]);
    scales.push_back(0.0f);
    cleaner.defineAspScales(scales);
    ASSERT_GE(cleaner.mtaspclean(), 0);

    for (Int term = 0; term < nterms; ++term) {
        SCOPED_TRACE(term);
        Matrix<Float> model(shape), residual(shape);
        ASSERT_TRUE(cleaner.getModel(term, model));
        ASSERT_TRUE(cleaner.getResidual(term, residual));

        Matrix<Float> expectedModel(shape, 0.0f);
        expectedModel(source_) = gain * flux[term];
        EXPECT_NEAR(model(source_), expectedModel(source_), tolerance);
        EXPECT_LT(casacore::max(casacore::abs(model - expectedModel)), tolerance);
        EXPECT_LT(casacore::max(casacore::abs(residual - (1.0f - gain) * dirtyPeak[term] * response)),
                  tolerance);
    }
}

TEST_P(WAspAlignmentTest, FullImageHessianRecoversTaylorFlux)
{
    const IPosition shape = GetParam();
    const Matrix<Float> response = pointResponse(shape, source_);
    MTAspMatrixCleaner cleaner;
    ASSERT_NO_FATAL_FAILURE(initializeCleaner(cleaner, response));

    ASSERT_TRUE(cleaner.computePrincipalSolution());
    for (Int term = 0; term < nterms; ++term) {
        SCOPED_TRACE(term);
        Matrix<Float> residual(shape);
        ASSERT_TRUE(cleaner.getResidual(term, residual));
        EXPECT_NEAR(residual(source_), flux[term], tolerance);
        EXPECT_LT(casacore::max(casacore::abs(residual - flux[term] * response)), tolerance);
    }
}

INSTANTIATE_TEST_SUITE_P(
    ImageShapes, WAspAlignmentTest,
    ::testing::Values(IPosition(2, 64, 64), IPosition(2, 63, 63),
                      IPosition(2, 63, 64), IPosition(2, 64, 63)));

} // namespace

TEST(HummbeeTest,  AppLevelMfsRestore) {

  // Get the test name
  std::string testName = ::testing::UnitTest::GetInstance()->current_test_info()->name();

  // Create a unique directory for this test case
  path testDir = current_path() / testName;

  // create test dir 
  std::filesystem::create_directory(testDir);

    copy(goldDir/"unittest_hummbee_mfs_revE_restore.psf", testDir/"unittest_hummbee_mfs_revE_restore.psf", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE_restore.residual", testDir/"unittest_hummbee_mfs_revE_restore.residual", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE_restore.sumwt", testDir/"unittest_hummbee_mfs_revE_restore.sumwt", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE_restore.weight", testDir/"unittest_hummbee_mfs_revE_restore.weight", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE_restore.model", testDir/"unittest_hummbee_mfs_revE_restore.model", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE_restore_gold.image", testDir/"unittest_hummbee_mfs_revE_restore_gold.image", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE_restore.pb", testDir/"unittest_hummbee_mfs_revE_restore.pb", copy_options::recursive);
    copy(goldDir/"unittest_hummbee_mfs_revE_restore_gold.image.pbcor", testDir/"unittest_hummbee_mfs_revE_restore_gold.image.pbcor", copy_options::recursive);

  // Set the current working directory to the test directory
  current_path(testDir);

   // Check that the return value is true
  std::string imageName = "unittest_hummbee_mfs_revE_restore";
  std::string modelImageName = "unittest_hummbee_mfs_revE_restore.image";
  std::string deconvolver="asp", specmode="mfs";
  std::vector<float> scales;
  float largestscale = -1;
  float fusedthreshold = 0.007;
  int nterms=1;
  float gain=0.2;
  float threshold=2.6e-07;
  float nsigma=0.0;
  int cycleniter=3;
  float cyclefactor=1.0;
  std::vector<std::string> mask;
  mask.resize(3);
  mask[0] = "box[[890pix,1478pix],[1908pix,2131pix]]";
  mask[1] = "box[[1794pix,1828pix],[2225pix,2232pix]]";
  mask[2] = "box[[2077pix,1989pix],[3270pix,2616pix]]";
  bool doPBCorr = false;
  std::string imagingMode="restore";


  HBReturnType hbr = Hummbee(imageName, modelImageName,
                 deconvolver,
                 scales,
                 largestscale, fusedthreshold,
                 nterms,
                 gain, threshold,
                 nsigma,
                 cycleniter, cyclefactor,
                 mask, specmode,
                 doPBCorr,
                 imagingMode
                 );

  // Check that the .image is generated
  path p1("unittest_hummbee_mfs_revE_restore.image");
  EXPECT_TRUE(exists(p1));

  PagedImage<Float> image("unittest_hummbee_mfs_revE_restore.image");
  PagedImage<Float> goldimage("unittest_hummbee_mfs_revE_restore_gold.image");
  // check the restored image is the same as the output of HTCSynthesisImager.makeFinalImages()
  float tol = 0.1;
  EXPECT_NEAR(image(IPosition(4,1072,1639,0,0)), goldimage(IPosition(4,1072,1639,0,0)), tol);
  EXPECT_NEAR(image(IPosition(4,3072,2406,0,0)), goldimage(IPosition(4,3072,2406,0,0)), tol);

  ////// test for restore with pbcor //////
  remove_all(current_path()/"unittest_hummbee_mfs_revE_restore.image");
  doPBCorr = true;

  hbr = Hummbee(imageName, modelImageName,
                 deconvolver,
                 scales,
                 largestscale, fusedthreshold,
                 nterms,
                 gain, threshold,
                 nsigma,
                 cycleniter, cyclefactor,
                 mask, specmode,
                 doPBCorr,
                 imagingMode
                 );

  // Check that the .image .image.pbcor are generated
  path p2("unittest_hummbee_mfs_revE_restore.image");
  path p3("unittest_hummbee_mfs_revE_restore.image.pbcor");
  EXPECT_TRUE(exists(p2) && exists(p3));

  PagedImage<Float> pbcor("unittest_hummbee_mfs_revE_restore.image.pbcor");
  PagedImage<Float> goldpbcor("unittest_hummbee_mfs_revE_restore_gold.image.pbcor");
  // check the restored image.pbcor is the same as the output of HTCSynthesisImager.makeFinalImages()
  //std::cout << "pbcor " << pbcor(IPosition(4,1072,1639,0,0)) << " , gold pbcor " << goldpbcor(IPosition(4,1072,1639,0,0)) << std::endl;
  EXPECT_NEAR(pbcor(IPosition(4,1072,1639,0,0)), goldpbcor(IPosition(4,1072,1639,0,0)), tol);
  EXPECT_NEAR(pbcor(IPosition(4,3072,2406,0,0)), goldpbcor(IPosition(4,3072,2406,0,0)), tol);

  // Set the current working directory back to the parent dir
  current_path(testDir.parent_path());

  remove_directory(testDir);

}


};
