//# roadrunner.cc: Driver for the AWProject class of FTMachines
//# Copyright (C) 2021, 2026
//# Associated Universities, Inc. Washington DC, USA.
//#
//# This program is free software; you can redistribute it and/or modify it
//# under the terms of the GNU General Public License as published by the Free
//# Software Foundation; either version 2 of the License, or (at your option)
//# any later version.
//#
//# This program is distributed in the hope that it will be useful, but WITHOUT
//# ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
//# FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
//# more details.
//#
//# You should have received a copy of the GNU General Public License along
//# with this program; if not, write to the Free Software Foundation, Inc.,
//# 675 Massachusetts Ave, Cambridge, MA 02139, USA.
//#
//# Correspondence concerning AIPS++ should be addressed as follows:
//#        Internet email: aips2-request@nrao.edu.
//#        Postal address: AIPS++ Project Office
//#                        National Radio Astronomy Observatory
//#                        520 Edgemont Road
//#                        Charlottesville, VA 22903-2475 USA
//#
//# $Id$

//
//================================================================================
//
#define LIBRA_USE_HPG
#include <libracore/rWeightor.h>
#include <libracore/DataIterations.h>
#include <libracore/DataBase.h>
#include <libracore/MakeComponents.h>
#include <roadrunner.h>

std::exception_ptr CFServerThreadExceptionPtr_g = nullptr;

std::shared_ptr<refim::FTMachine> ftm_g;
hpg::CFSimpleIndexer cfsi_g({1,false},{1,false},{1,true},{1,true}, 1);
std::shared_ptr<hpg::RWDeviceCFArray> dcfa_sptr_g;
bool isRoot=true;

//
//---------------------------------------------------------------------------------------
//
std::tuple<bool, std::shared_ptr<hpg::RWDeviceCFArray>>
prepCFEngine(casa::refim::MakeCFArray& mkCF,
	     bool WBAwp, int nW,
	     int ispw, double spwRefFreq,
	     int nDataPol,
	     casacore::ImageInterface<casacore::Float>& skyImage,
	     casacore::Vector<Int>& polMap,
	     std::shared_ptr<casa::refim::CFStore2>& cfs2_l
	     )
{
  LogIO log_l(LogOrigin("roadrunner","prepCFEngine"));

  //casa::refim::MakeCFArray mkCF(mndx,conj_mndx);

  casacore::Vector<Int> wNdxList;
  casacore::Vector<Int> spwNdxList;
  std::vector<int> cfShapeList;
  std::chrono::time_point<std::chrono::steady_clock>
    startMkCF=std::chrono::steady_clock::now();
  auto ret=
    mkCF.makeRWDArray(WBAwp,  nW,
		      skyImage,
		      polMap,
		      cfs2_l,
		      ispw, spwRefFreq,
		      nDataPol,
		      wNdxList, spwNdxList);
  auto endMkCF = std::chrono::steady_clock::now();
  std::chrono::duration<double> runtimeMkCF = endMkCF - startMkCF;
  bool newCF=std::get<0>(ret);
  std::shared_ptr<hpg::RWDeviceCFArray> dcf_sptr;
  if (newCF)
    {
      casa::refim::MyCFArray cfArray;
      cfShapeList = std::get<4>(ret);
      log_l << "Make CF Array run time: " << runtimeMkCF.count() << " sec" << LogIO::POST;
      log_l //<< "CF W list: " << wNdxList << endl
	<< "CF SPW List: " << spwNdxList << LogIO::POST
	<< "CF Shapes: ";
      for(auto s : cfShapeList) log_l << s << " "; log_l << LogIO::POST;
      cfsi_g = get<2>(ret);

      dcf_sptr = std::get<3>(ret);

      log_l << "done." << LogIO::POST;
    }
  return std::make_tuple(newCF,dcf_sptr);
}
//
//---------------------------------------------------------------------------------------
//
void CFServer(libracore::ThreadCoordinator& thcoord,
	      casa::refim::MakeCFArray& mkCF,
	      bool& WBAwp, int& nW,
	      casacore::ImageInterface<casacore::Float>& skyImage,
	      casacore::Vector<Int>& polMap,
	      std::shared_ptr<casa::refim::CFStore2>& cfs2_l,
	      std::vector<int>& spwidList,
	      std::vector<double>& spwRefFreqList,
	      int& nDataPol)
{
  try
    {
      LogIO os(LogOrigin("roadrunner","CFServer"));
      for(auto ispw : spwidList)
	{
	  os << ".................CFServer................" << LogIO::POST;

	  //Declare the in-memory CFCache dirty.  Specifically, the memory
	  //accessed by the dcfa_sptr_g point should be considered dirty and
	  //remain so till prepCFEngine returns.
	  thcoord.setCFReady(false);
	  // Using the global VB to get SPWID.  While mostly reliable, vb_g
	  // is used in the main thread while CFServer runs in another
	  // thread.  This can lead to runtime issues. If this list can be
	  // determined up front before starting the data iteration (which
	  // uses two threads), this can be made reliable.
	  double spwRefFreq = spwRefFreqList[ispw];//spwRefFreqList[ispw];
	  // int vbSPWID=(vb_g)->spectralWindows()(0);
	  os << "iSPW: " << ispw
	     << ", SPW Ref. Freq. (Hz): " << spwRefFreq
	     << " conjBeams: " << mkCF.conjBeams()
	     << LogIO::POST;
	  auto ret = prepCFEngine(mkCF,
				  WBAwp, nW,
				  //vbSPWID,
				  ispw,
				  spwRefFreq,nDataPol,
				  skyImage,
				  polMap,
				  cfs2_l);
	  thcoord.newCF=std::get<0>(ret);
	  dcfa_sptr_g = std::get<1>(ret);

	  thcoord.setCFReady(true);
	  thcoord.Notify_CFReady();
	  os << ".................CFServer waitForCFSent................" << LogIO::POST;
	  if (thcoord.isEoD())
	    {
	      os << ".................EoD detected (CFServer exiting)................" << LogIO::POST;
	      return;
	    }
	  thcoord.waitForCFSent();

	  if (
	      ((nW == 1) && (WBAwp == true)) ||  // A-only projection
	      ((nW > 1) && (WBAwp == false)) // W-only projection
	      )
	    {
	      thcoord.setEoD(true);
	      return;
	    }
	  // if (vi2_cfsrvr->moreChunks())
	  //  {
	  //    vi2_cfsrvr->nextChunk();
	  //    vi2_cfsrvr->origin(); // So that the associated vb is valid
	  //    cerr << "Next SPWID from vi2_cfsrvr: " << vb_cfsrvr->spectralWindows()(0) << endl;
	  //  }
	}
    }
  catch (...)
    {
      // First setup the global pointer to the exception on the top of
      // the stack of this thread.
      CFServerThreadExceptionPtr_g = std::current_exception();

      // Now unblock the parent thread.
      thcoord.setCFReady(true);
      thcoord.Notify_CFReady();
      // Also notify that the CFServer thread is treating this
      // condition as EoD
      thcoord.setEoD(true);
    }
}
//
//---------------------------------------------------------------------------------------
//
std::vector<std::vector<int>>
readMNdxText(const std::string& fileName)
{
  std::string line;
  std::vector<std::vector<int>> mat;
  std::ifstream ifs(fileName);

  if (!ifs)
    throw(AipsError(String("Error in reading file "+fileName)));

  auto split = [] (const std::string &s) -> std::vector<int>
    {
     std::vector<int> elems;
     std::istringstream iss(s);
     while(!iss.eof())
       {
	 int v;
	 iss >> v;
	 elems.push_back(v);
       }
     return elems;
    };

  while(std::getline(ifs,line))
    {
      std::vector<int> tok = split(line);
      mat.push_back(tok);
    }

  return mat;
}
//
//---------------------------------------------------------------------------------------
//
std::tuple<PolMapType, PolMapType>
makeMNdx(const std::string& fileName,
	 const Vector<int>& polMap,
	 const int& nGridPlanes)
{
  PolMapType mndx,conj_mndx;
  uint nDataPlanes=polMap.nelements();
  {
    std::vector<std::vector<int>> tt;
    try
      {
	tt = readMNdxText(fileName);
      }
    catch (AipsError &e)
      {
	// If fileName was not found or was unreadable, built a
	// vis-to-image map based on number of image plane and length
	// of vis vector.
	LogIO log_l(LogOrigin("roadrunner","makeMNdx"));
	log_l << e.what() << LogIO::WARN << LogIO::POST;

	// Resize and initialize the vis-to-image-planes map.
	// tt.shape = nGridPlanes rows x nDataPlanes columns
	tt.resize(nGridPlanes);
	{
	  for(uint i=0; i<tt.size(); i++)
	    {
	      tt[i].resize(nDataPlanes,-1);
	      // Special case where all visibilities map to a single
	      // image plane.
	      if (nGridPlanes==1)
		{
		  uint k=0;
		  for(uint j=0; j < tt[i].size(); j++)
		    {
		      if (polMap[j] >= 0) tt[i][j] = k++;
		      else tt[i][j]=polMap[j];
		    }
		}
	      else
		// Diagonal Mueller map.
		tt[i][i] = i;
	    }
	}
	// Some user support...
	{
	  log_l << "Setting Mueller map to ";

	  for( auto row : tt)
	    {
	      log_l << "| ";
	      for (auto col : row)
		log_l << col << " ";
	      log_l << "|";
	    }
	  log_l<<LogIO::POST;
	  log_l << "If this is not correct, to override it please provide a file named stokesI.mndx "
                << "with the mapping between image planes and visibility polarization vector."
		<< LogIO::POST;
	}
      }

    // Convert from STL to CASACore vector
    mndx.resize(tt.size());
    int i=0;
    for(auto r : tt)
      {
	mndx[i].resize(r.size());
	int j=0;
	for(auto c : r) mndx[i][j++]=c;
	i++;
      }
  }

  // Do some elementary error checks
  if ((mndx.nelements() < (uint)nGridPlanes) || (mndx[0].nelements() != nDataPlanes))
    {
      LogIO log_l(LogOrigin("roadrunner","makeMNdx"));
      log_l << "Expected Mueller index of shape "
	    << nGridPlanes << "x" << nDataPlanes
	    << ". Got of shape "
	    << mndx.nelements() << "x" << mndx[0].nelements()
	    << LogIO::EXCEPTION;
    }
  conj_mndx.assign(mndx);

  // Make the equivalent conj MCMAKE_CURRENT_SOURCE_DIRNdx.  Is this general enough to make conj_mndx from mndx?
  for(int i=nGridPlanes-1,  ii=0;
      (i>=0) && (ii<(int)nGridPlanes);
      i--,ii++)
    for (int j=nDataPlanes-1, jj=0;
	 (j>=0) && (jj<(int)nDataPlanes);
	 j--,jj++)
      conj_mndx[ii][jj] = mndx[i][j];

  return make_tuple(mndx,conj_mndx);
}
//
//---------------------------------------------------------------------------------------
//
double getMakeHPGVBTime(std::shared_ptr<casa::refim::VisibilityResamplerBase>& vr)
{
  if (vr->name()=="HPGResampler")
    return ((AWVisResamplerHPG*)(&*vr))->getMakeHPGVBTime();
  return 0.0;
}

//
//---------------------------------------------------------------------------------------
//
// Get the return value from the provided std::future<T>.  Issue a
// message if the associated thread is still running.
//
auto get_async_status(std::shared_future<
		      std::tuple<std::shared_ptr<casa::refim::CFStore2>,
		      std::shared_ptr<casa::refim::CFStore2>,
		      std::exception_ptr>>& future_status,
		      LogIO& log_l)
{
    using namespace std::chrono_literals;
    // Non-blocking check to find if the thread is still running
    if (future_status.wait_for(0ms) == std::future_status::timeout)
      log_l << "Waiting for the CFS ctor thread to finish..." << LogIO::POST;
    else
      log_l << "CFS is ready!" << LogIO::POST;

    return future_status.get();
};

//
//---------------------------------------------------------------------------------------
// The return value is of type ReturnType, which is a std::map<int, double>.  The structure of the map is as follows.
// Enums for the key (the first tempalate-type) is
// ReturnType(CUMULATIVE_GRIDDING_ENGINE_TIME) --> Total time taken by the Gridding/deGridding kernel (griddingEngine_time).
// ReturnType(IMAGING_TIME) --> Total time taken to make the image (griddingTime).  This includes the overheads FFT + move to host memory.
// ReturnType(IMAGING_RATE) --> The rate of gridding in units of Vis/sec (allVol/griddingTime).
// ReturnType(SOW) --> Sum of weights (sow(IPosition(4,0,0,0,0))).
// ReturnType(NVIS) --> Number of visibilities processed (visResampler->getVisGridded()).
// ReturnType.(DATA_VOLUME) --> Number of bytes of data used (visResampler->getDataVolume()).
// ReturnType(MAKEVB_TIME) --> Cumulative time spend in packing the in-memory data for HPG (getMakeHPGVBTime(visResampler)).
auto Roadrunner(//bool& restartUI, int& argc, char** argv,
		std::string& MSNBuf, std::string& imageName, std::string& modelImageName,
		std::string& dataColumnName,
		std::string& sowImageExt, std::string& cmplxGridName,
		int& NX, int& nW, float& cellSize,
		std::string& stokes, std::string& refFreqStr, std::string& phaseCenter,
		std::string& weighting, std::string& rmode,  float& robust,
		std::string& ftmName, std::string& cfCache, std::string& imagingMode,
		bool& WBAwp,
		std::string& fieldStr, std::string& spwStr, std::string& uvDistStr,
		bool& doPointing, bool& normalize, bool& doPBCorr,
		bool& conjBeams, float& pbLimit, std::vector<float>& posigdev,
		bool& doSPWDataIter) -> RRReturnType
{
  // LogFilter filter(LogMessage::NORMAL);
  // LogSink::globalSink().filter(filter);
  RRReturnType rrr;

  try
    {
      LogIO log_l(LogOrigin("roadrunner","Roadrunner"));
      // set the default of rmode to be "norm"
      if (rmode =="")
        rmode = "norm";

      // put the guard here so in the UI() users don't need to correct `rmode` if they don't know how to
      if (weighting == "briggs" && rmode !="norm")
	{
	  log_l << "'rmode' parameter set to 'norm' for Briggs weighting to function correctly"
		<<  LogIO::WARN << LogIO::POST;
	  rmode = "norm";
	}
      // Set safe defaults...
      casa::refim::FTMachine::Type dataCol_l=casa::refim::FTMachine::CORRECTED;
      if (imagingMode=="predict")       dataCol_l=casa::refim::FTMachine::MODEL;

      // ...override with user-settings (since they insist).
      if      (dataColumnName=="data")      dataCol_l=casa::refim::FTMachine::OBSERVED;
      else if (dataColumnName=="model")     dataCol_l=casa::refim::FTMachine::MODEL;
      else if (dataColumnName=="corrected") dataCol_l=casa::refim::FTMachine::CORRECTED;

      // Install a terminate handler to inform that Libhpg() RAII
      // class could not be instanciated (typically because of CUDA
      // issues. E.g. when gridder=awphpg, but there is no CUDA and/or
      // a GPU).
      std::set_terminate([]()
			 {
			   std::cout << "Unhandled exception, or an error not reported as a C++ exception"
				     << std::endl << std::flush;
			   std::abort();
			 });
      // A RAII class instance that manages the HPG initialize/finalize scope.
      // And hpg::finalize() is called when this instance goes out of
      // scope.
      LibHPG libhpg(ftmName=="awphpg",&std::cerr);

      bool const doSow = sowImageExt != "";
      // to prevent using the same image name by all ranks, we insert
      // substrings into the given image name that encode the rank number
      // on all ranks but the root
      std::string imageNamePrefix =
	imageName.substr(0, imageName.find_last_of("."));

      //
      // -------------------------------------- End of UI -------------------------------------------------------------------
      //

      Timer timer;
      double griddingTime=0;
      {
	Directory dirObj(modelImageName);
	if ((modelImageName!="") && ((!dirObj.exists()) || (!dirObj.isReadable())))
	  {
	    std::string msg;
	    msg="Model image \""+modelImageName + "\" not found.";
	    throw(AipsError(msg));
	  }
      }
      // The scope below has the scientific code. That's where runtime
      // exceptions will happen.  So enclose it in a try-catch clause.
      //---------------------------------------------------------------------------------------
      // Construct the CFCache and CFSes.
      //
      std::shared_ptr<refim::CFCache> cfc(new refim::CFCache(cfCache.c_str()));

      casa::refim::SynthesisUtils::CFCHelperCodes whichCFS=casa::refim::SynthesisUtils::CFCHelperCodes::MAKE_CFCFS;
      if (imagingMode == "psf" || imagingMode=="weight" )
	whichCFS=casa::refim::SynthesisUtils::CFCHelperCodes::MAKE_WTCFS;

      // Initialize the CFC and construct the in-memory CFSes.  The CFSes
      // can be extracted from CFC at any point after this call.
      std::vector<std::string> blank={""};
      double pa=360.0, dpa=400.0;
      refim::CFCache* cfCacheObj=cfc.get();
      std::string cfcMode="dryrun";

      std::future<std::tuple<std::shared_ptr<casa::refim::CFStore2>,
			     std::shared_ptr<casa::refim::CFStore2>,
			     std::exception_ptr>> cfsCtor_ret =
	std::async(std::launch::async,
		   &casa::refim::SynthesisUtils::constructCFS,
		   std::ref(cfCacheObj), std::ref(blank),std::ref(blank),
		   std::ref(cfcMode), std::ref(pa), std::ref(dpa),
		   std::ref(whichCFS));
      std::shared_future<std::tuple<std::shared_ptr<casa::refim::CFStore2>,
				    std::shared_ptr<casa::refim::CFStore2>,
				    std::exception_ptr>>
	shared_cfsCtor_ret = cfsCtor_ret.share();

      log_l << "Started CFS ctor in a thread..." << LogIO::POST;
      //
      // Simulate the catch block for exceptions thrown immediately
      // from a constructCFS() in a separate thread, giving it
      // sufficient time (1s) to start execution.
      //
      {
	// Blocking check to find if the thread is still running.
	if (shared_cfsCtor_ret.wait_for(1s) != std::future_status::timeout)
	  {
	    auto ret=shared_cfsCtor_ret.get();
	    if (std::get<2>(ret) != nullptr) std::rethrow_exception(std::get<2>(ret));
	  }
      };

      //---------------------------------------------------------------------------------------

      //-------------------------------------------------------------------
      // Load the selected MS.  The original ms (thems), the selected
      // MS and the MSSelection objects are modified.  The selected
      // list of SPW and FIELD IDs are also generated.  All these are
      // currently internal but public members of the DataBase class.
      //

      //
      // A plug-in lambda function for DataBase to run soon after opening the MS.
      //
      auto verifyMS=
	[&dataCol_l,&dataColumnName,&imagingMode](const MeasurementSet& ms)
	{
	  if (
	      ((dataCol_l == casa::refim::FTMachine::MODEL) && !(ms.tableDesc().isColumn("MODEL_DATA"))) ||
	      ((dataCol_l == casa::refim::FTMachine::CORRECTED) && !(ms.tableDesc().isColumn("CORRECTED_DATA"))) ||
	      ((dataCol_l == casa::refim::FTMachine::OBSERVED) && !(ms.tableDesc().isColumn("DATA")))
	      )
	    throw(AipsError("MS verification error: "
			    "The requested data column (\""+dataColumnName+"\") for mode="
			    +imagingMode+" not found.  Bailing out."));
	};

      DataBase db(MSNBuf, fieldStr, spwStr, uvDistStr, WBAwp, nW,
		  doSPWDataIter,verifyMS);

      // mssFreqSel is used below by setSpwFreqSelection (range boundaries for the FTM).
      Matrix<Double> mssFreqSel = db.msSelection.getChanFreqList(NULL, true);

      // Compute the reference frequency from all selected channel frequencies.
      // db.spwRefFreqList is populated during DataBase construction and correctly
      // expands any spw= selection (including finer selections like "2:10~30;5:20~30").
      {
	double refFreqHz = 0;
	refFreqStr = librautils::computeReferenceFrequency(refFreqStr, db.fullFreqList, refFreqHz);
	if (refFreqHz > 0)
	  log_l << "Sky image reference frequency: " << refFreqHz / 1e9 << " GHz" << LogIO::POST;
	else
	  log_l << "Sky image reference frequency: " << refFreqStr << LogIO::POST;
      }
      //
      //-------------------------------------------------------------------
      // Make the empty grid with the sky image coordinates
      //
      Vector<Int> imSize(2,NX);
      String mode="mfs", startModelImageName="";

      // casacore::MDirection pc;
      // Int pcField = casa::refim::getPhaseCenter(selectedMS,pc);
      // std::ostringstream oss;
      // pc.print(oss);
      //      cerr << "PC = " << oss << endl;

      TempImage<Complex> cgrid=makeEmptySkyImage(*(db.vi2_l), db.selectedMS, db.msSelection,
						 imSize, cellSize, phaseCenter,
						 stokes, refFreqStr, mode);
      PagedImage<Float> skyImage(cgrid.shape(),cgrid.coordinates(), imageName);
      //      cgrid.table().markForDelete();

      // Setup the weighting scheme in the supplied VI2
      weightor(*(db.vi2_l),
	       cgrid.coordinates(), // CSys of the sky image
	       cgrid.shape(),       // X-Y shape of the sky image
	       weighting,
	       rmode,
	       casacore::Quantity(0.0, "Jy"),  // noise
	       robust);

      // remove all images except the reduced one on the root rank
      if (!isRoot)
	skyImage.table().markForDelete();

      StokesImageUtil::From(cgrid, skyImage);
      if(db.vb_l->polarizationFrame()==MSIter::Linear)
	StokesImageUtil::changeCStokesRep(cgrid,StokesImageUtil::LINEAR);
      else
	StokesImageUtil::changeCStokesRep(cgrid, StokesImageUtil::CIRCULAR);

      //-------------------------------------------------------------------
      // Wait for CFS ctor thread to finish...
      //
      {
	//auto ret=cfsCtor_ret.get();
	auto ret=get_async_status(shared_cfsCtor_ret,log_l);
	if (std::get<2>(ret) != nullptr) std::rethrow_exception(std::get<2>(ret));
      }
      //-------------------------------------------------------------------
      // Create the AWP FTMachine.  The AWProjectionFT is construed
      // with the re-sampler depending on the ftmName (AWVisResampler
      // for ftmName='awproject' or AWVisResamplerHPG for
      // ftmName='awphpg')
      //
      MPosition loc;
      MeasTable::Observatory(loc, MSColumns(db.selectedMS).observation().telescopeName()(0));
      Bool useDoublePrec=true, aTermOn=true, psTermOn=false, mTermOn=false,
	doPSF=(imagingMode=="psf");

      std::shared_ptr<refim::VisibilityResamplerBase> visResampler =
	createAWPFTMachine(ftmName, modelImageName, ftm_g,
			   cfc,
			   String("EVLA"),
			   loc,
			   //cfBufferSize, cfOversampling,
			   WBAwp,nW,
			   useDoublePrec,
			   aTermOn,
			   psTermOn,
			   mTermOn,
			   doPointing,
			   doPBCorr,
			   conjBeams,
			   pbLimit,
			   posigdev,
			   imageNamePrefix,
			   imagingMode
			   );
      {
	// Matrix<Double> mssFreqSel;
	// mssFreqSel  = db.msSelection.getChanFreqList(NULL,true);
	// Send in Freq info.
	ftm_g->setSpwFreqSelection( mssFreqSel );

	if (doPSF) assert((ftm_g->ftmType()==casa::refim::FTMachine::PSF));
      }

      //-------------------------------------------------------------------
      // Iterate over the MS, trigger the gridding.
      //
      cgrid.set(Complex(0.0));
      Matrix<Float> weight;
      db.vi2_l->originChunks();
      db.vi2_l->origin();

      // If no normalization is requested, AWProjectWBFT should not grid
      // for .weight image.
      //
      // This de-couples calculations for .weight, .psf, .residual, which
      // can now be done independently and in any order.
      //
      // The run for .residual image also save the sumwt image, since that
      // matches what production CASA does.  Which SoW out of .weight,
      // .psf, or .residual runs is the appropriate one is unresolved.
      // Probably all should be used, but this needs to be carefully
      // worked out.
      //if (!normalize)
	ftm_g->setPBReady(true);

      if (imagingMode=="predict")
	ftm_g->initializeToVis(cgrid,*(db.vb_l));
      else
	ftm_g->initializeToSky(cgrid, weight, *(db.vb_l));

      timer.mark();

      std::shared_ptr<casa::refim::CFStore2> cfs2_l;
      if (cfc)
	{
	  if (doPSF || (imagingMode=="weight")) cfs2_l =  cfc->getWTCFS();
	  else cfs2_l = cfc->getCFS();
	}

      Vector<int> chanMap, polMap;
      visResampler->getMaps(chanMap, polMap);
      int nGridPlanes = skyImage.shape()[2];
      PolMapType mndx, conj_mndx;
      {
	auto ret = makeMNdx(std::string("stokesI.mndx"), polMap, nGridPlanes);
	mndx      = std::get<0>(ret);
	conj_mndx = std::get<1>(ret);

	auto prt = [&log_l](std::string tag, PolMapType& p) -> void
		   {
		     log_l << tag << LogIO::POST;
		     for( auto row : p)
		       {
			 for (auto col : row) log_l << col << " ";
			 log_l << LogIO::POST;
		       }
		   };
	prt(std::string("mndx:"),mndx);
	prt(std::string("cmndx:"),conj_mndx);
      }

      int nDataPol;
      // Extract the number of polarizations in the data (nDataPol).
      db.vi2_l->originChunks();
      db.vi2_l->origin();
      nDataPol  = db.vb_l->flagCube().shape()[0];

      //
      // Finally, the data iteration loops.
      //-----------------------------------------------------------------------------------
      double griddingEngine_time=0.0, dataIO_time=0.0;
      unsigned long vol=0,nRows=0;
      ProgressMeter pm(1.0, db.vi2_l->ms().nrow(),
		       "Gridding", "","","",true);
      DataIterator di(isRoot,dataCol_l);

      //-----------------------------------------------------------------------------------
      // Lambda function called in the DataIterator::dataIter().  This
      // consumes the VB inside iterator loops
      //
      // Uses ftm_g, doPSF, dataCol_l
      //-----------------------------------------------------------------------------------

      //
      // Returns a std::vector<double> of length >=2.
      // The first item contains the number of bytes of visibilities read/written.
      // The second item contains the time taken to read/write the visibilities.
      //
      // The returned vector can be longer than 2 elements, with
      // an application-specific interpretation of the rest of the
      // elements of the vector.
      //

      auto dataConsumerFTM =
	[&imagingMode, &doPSF, &dataCol_l]
	(vi::VisBuffer2 *vb_l, vi::VisibilityIterator2 *vi2_l)
      {
	std::chrono::time_point<std::chrono::steady_clock> dataIO_start;
	std::chrono::duration<double> thisIOTime;

	Cube<Complex> dataCube;
	if (imagingMode=="predict")
	  {
	    // Predict the data into the VB (presumably the name get()
	    // means "get the data from the complex grid into the VB")
	    ftm_g->get(*vb_l,0);

	    // Write the VB to the specific data column.  Predicted data
	    // in the in-memory model is always in the VB::visCubeModel.
	    // So always make that persistent in the specified column of
	    // the VI.
	    dataIO_start = std::chrono::steady_clock::now();

	    // Extract the predicted data in the dataCube for writting it back to the data base.
	    dataCube=vb_l->visCubeModel();

	    if (dataCol_l==casa::refim::FTMachine::MODEL)          {vi2_l->writeVisModel(dataCube);}
	    else if (dataCol_l==casa::refim::FTMachine::CORRECTED) {vi2_l->writeVisCorrected(dataCube);}
	    else                                                   {vi2_l->writeVisObserved(dataCube);}

	    thisIOTime = std::chrono::steady_clock::now() - dataIO_start;
	  }
	else
	  {
	    // Read the data from a specific data column into the
	    // in-memory buffer
	    dataIO_start = std::chrono::steady_clock::now();

	    if (dataCol_l==casa::refim::FTMachine::CORRECTED)   {dataCube=vb_l->visCubeCorrected();}
	    else if (dataCol_l==casa::refim::FTMachine::MODEL)  {dataCube=vb_l->visCubeModel();}
	    else                                                {dataCube=vb_l->visCube();}

	    // Set the dataCube for consumstion in ftm_g->put()
	    vb_l->setVisCube(dataCube);

	    thisIOTime = std::chrono::steady_clock::now() - dataIO_start;

	    // Grid the data from the VB (presumably the name put()
	    // means "put the data from the VB into the complex grid")
	    ftm_g->put(*vb_l,-1,doPSF);
	  }

	std::vector<double> ret={(double)dataCube.shape().product()*sizeof(Complex), thisIOTime.count()};
	return ret;
      };
      //
      //-----------------------------------------------------------------------------------
      //
      //-----------------------------------------------------------------------------------
      // Start the data iterations.
      //
      if (ftm_g->name() != "AWProjectWBFTHPG")
	{
	  auto ret = di.dataIter(db.vi2_l, db.vb_l,
				 dataConsumerFTM);
	  griddingEngine_time += ret[2];
	  dataIO_time += ret[3];
	  vol += ret[1];
	  nRows += ret[4];
	}
      else // if (ftm_g->name()=="AWProjectWBFTHPG")
	{
	  // Start the CFServer in a separate thread.  This thred does
	  // a look-ahead for the set of CFs required and loads them
	  // in the memory data structure needed for sending them to
	  // the device.  All this gets done in parallel with the
	  // gridding which is managed by the main thread (this
	  // thread).
	  //
	  // Gridding/De-gridding is triggered via di.dataIter() call
	  // below, which is modified by lambda functions supplied to
	  // cooridinate with the CFServer thread.
	  //

	  // The static_cast in the following would emit a
	  // std::exception if visResampler can't be cast to
	  // refim::AWVisResamplerHPG.  This is appropriate since
	  // currently MakeCFArray is used only with
	  // AWVisResamplerHPG.
	  std::string HPGDeviceName_p;
	  hpg::Device HPGDevice_p;
	  std::tie(HPGDeviceName_p, HPGDevice_p) =
	    static_cast<refim::AWVisResamplerHPG &>(*visResampler).getHPGDevice();
	  casa::refim::MakeCFArray mkCF(mndx,conj_mndx, HPGDevice_p, conjBeams);

	  // To get messages from ThreadCoordinator, pass &cerr (or
	  // any other ostream*) to the constructor.
	  //
	  // TODO: LogIO.output(), which returns the internal ostream
	  // pointer, does not work. Why? SB: Probably because LogIO
	  // is not thread-safe.
	  libracore::ThreadCoordinator thcoord;
	  thcoord.newCF=false;

	  auto cfPrep = std::async(std::launch::async,
				   &CFServer,
				   std::ref(thcoord),
				   std::ref(mkCF),
				   std::ref(WBAwp), std::ref(nW),
				   std::ref(skyImage),
				   std::ref(polMap),
				   std::ref(cfs2_l),
				   std::ref(db.spwidList),
				   std::ref(db.spwRefFreqList),
				   std::ref(nDataPol));
	  // First set of CFs have to be ready before proceeding. The
	  // ThreadCoordinator state after this remains CFReady=true,
	  // since the call to .waitForCFReady_or_EoD() in the
	  // DataIterator should immediately return.  The CFReady state is
	  // reset in the lambda function code passed to the DataIterator
	  // for thread coordination.
	  thcoord.waitForCFReady_or_EoD();

	  //-------------------------------------------------------------------------------------------
	  // Lambda functions with the code to coordinate the two threads
	  // via the data iteration loops in the DataIterator object.  The
	  // following functions assume that the MS iteraters over the SPW
	  // axis.
	  //
	  // If the VB has a new SPW ID, increment the index into the list
	  // of the selected SPW IDs, and wait for CFReady signal from the
	  // CFServer thread. Once that is received, send the current CFSI
	  // and DeviceCFArray to the visResampler. This function is used
	  // in the chunk iterations of VI2.  When this returns,
	  // VisResampler is ready for gridding, which is then triggered.
	  // That in-turn first sends the current DeviceCFArray to the
	  // device and issues the CFSent signal via a call to the
	  // notifyCFSent() function.  This unblocks the CFServe thread,
	  // which proceeds to load the next CF set.
	  //
	  auto waitForCFReady =
	    [&thcoord, &visResampler,&db](int& nVB, int& spwNdx)
	    {
	      if (db.vb_l->spectralWindows()(0) != db.spwidList[spwNdx])
		{
		  nVB=0;    // Reset the VB count for the new SPW
		  spwNdx++; // Advance the SPW ID counter
		  //
		  // At this point the internal state of the
		  // ThreadCoordinator object remains CFReady=True from an
		  // earlier call to thcoord.waitForCFReady_or_EoD(), soon
		  // after starting the CFServer thread
		  // (std::async(&CFServer,...).  This earlier call is to
		  // make sure that the code does not proceed to using the
		  // data iterators till the first CFs are loaded and
		  // ready for use in the memory.
		  //
		  // .setCFReady(false) explicitly sets the internal state
		  // of the ThreadCoordinator object to CFReady=false.
		  //
		  thcoord.waitForCFReady_or_EoD(); // Wait for notification from the CFServer
		  thcoord.setCFReady(false);
		}
	      if (thcoord.newCF)
		{
		  visResampler->setCFSI(cfsi_g);

		  //if (visResampler->set_cf(dcfa_sptr_g)==false)
		  //      cerr << "WFCFR: " << dcfa_sptr_g << endl;
		  if (visResampler->set_cf(std::move(dcfa_sptr_g))==false)
		    throw(AipsError("Device CFArray pointer is null in CFServer"));
		  thcoord.newCF=false;
		}
	    };
	  //-------------------------------------------------------------------------------------------
	  auto notifyCFSent =
	    [&thcoord,&log_l](const int& nVB)
	    {
	      if ((nVB==0) && (!thcoord.isEoD()))
		{
		  log_l << "gridderEngine: CFSent notification" << LogIO::POST;
		  thcoord.setCFSent(true);
		  thcoord.newCF=false;
		  thcoord.Notify_CFSent();
		  dcfa_sptr_g.reset();
		}
	    };
	  //-------------------------------------------------------------------------------------------

	  try
	    {
	      auto ret = di.dataIter(db.vi2_l, db.vb_l,
				     dataConsumerFTM,
				     waitForCFReady,
				     notifyCFSent);
	      griddingEngine_time += ret[2];
	      dataIO_time += ret[3];
	      vol += ret[1];
	      nRows += ret[4];
	    }
	  catch (AipsError &er)
	    {
	      throw(er);
	    }
	  // Trying to ensure that the CFServer thread gets the signal
	  // that EoD has been reached in the main thread.
	  thcoord.setEoD(true);
	  thcoord.setCFSent(true);
	  thcoord.Notify_CFSent();
	  //cfPrep.wait(); // The main thread does not have to wait for the CFServer thread to exit.
	}
      // End of data iteration loops
      //-----------------------------------------------------------------------------------

      rrr[CUMULATIVE_GRIDDING_ENGINE_TIME]=griddingEngine_time;
      log_l << "Cumulative time in griddingEngine: " << griddingEngine_time << " sec" << LogIO::POST;
      unsigned long allVol=vol;
      //log_l << "Total rows processed: " << allVol << LogIO::POST;

      if (imagingMode!="predict")
	{
	  if (cmplxGridName!="")
	    visResampler->saveGriddedData(cmplxGridName+".vis",cgrid.coordinates());

	  // Do the FFT of the grid on the device and get the grid and
	  // weights to the CPU memory.
	  //
	  // The call sequence is is
	  // AWProjectWBFT->finalizeToSky()-->AWVisResamplerHPG::finalizeToSky()-->[GPU
	  // FFT + gatherGrids()].  This gets the image to the FTM
	  // griddedData object, which is set to be the cgrid
	  // PagedImage<Complex> in roadrunner via FTM::initializeToSky().
	  ftm_g->finalizeToSky();

	  griddingTime += timer.real();

	  rrr[IMAGING_TIME]=griddingTime;
	  rrr[IMAGING_RATE]=allVol/griddingTime;

	  //log_l << "Gridding time: " << griddingTime << ". No. of rows processed: " << allVol << ".  Data rate: " << allVol/griddingTime << " rows/s" << LogIO::POST;
	  log_l << "Gridding time: " << griddingTime << ". Data I/O time: " << dataIO_time <<".  No. of bytes processed: " << allVol << std::endl
		<< "Data processing rate: " << allVol/griddingTime << " bytes/sec" << std::endl
		<< "Visibility I/O rate: " << allVol/dataIO_time << " bytes/sec" << std::endl
		<< "Vis processing rate: " << visResampler->getVisGridded()/griddingTime << " vis/sec" << std::endl
		<< "Row processing rate: " << nRows/griddingTime << " rows/sec" << std::endl
		<< "Data volume from VR: " << visResampler->getDataVolume() << " bytes" << std::endl
		<< LogIO::POST;

	  // Is the following block of code required?
	  {
	    // NB: to be safe, we ensure that value returned by getGridPtr()
	    // (a shared_ptr) releases its managed object as soon as we're
	    // done with it by assigning the value to a variable with block
	    // scope
	    size_t gridValuesCount;
	    auto gridValuesPtr = ftm_g->getGridPtr(gridValuesCount);
	    assert((size_t)((int)gridValuesCount) == gridValuesCount);

	    if (doSow)
	      {
		// NB: similar caution (as getSumWeightsPtr() value) is
		// warranted for value returned by getGridPtr()
		size_t gridWeightsCount;
		auto gridWeightsPtr = ftm_g->getSumWeightsPtr(gridWeightsCount);
	      }
	  }
	  // Normalize the image.  normalize=True will divide the FFT'ed
	  // image by the weights (which is SoW)
	  //
	  //Bool normalize=false;
	  ftm_g->getImage(weight, normalize);

	  casacore::Matrix<double> sow_dp=ftm_g->getSumWeights();
	  IPosition shp=sow_dp.shape();
	  // Save .sumwt in DP
	  // .sumwt is REQUIRED to be a float image somewhere in the CASA framework!
	  casacore::Array<float> sow(IPosition(4,shp(0),shp(1),1,1));
	  //casacore::Array<double> sow(IPosition(4,shp(0),shp(1),1,1));

	  for (auto i=0;i<shp(0);i++)
	    for (auto j=0;j<shp(1);j++)
	      sow(IPosition(4,i,j,0,0))=sow_dp(i,j);

	  rrr[SOW]=sow(IPosition(4,0,0,0,0));
	  {
	    // casacore::LogIO is not inherited from std::streams!  Can't use std::setprecision().
	    std::stringstream sowStr;
	    sowStr << "main: Sum of weights: "
		   << std::setprecision((std::numeric_limits<long double>::digits10 + 1))
		   << sow(IPosition(4,0,0,0,0)) << std::endl;
	    log_l << sowStr.str() << LogIO::POST;
	  }

	  // Save the SoW as an image.
	  if (doSow)
	    {
	      // Split any extension in imageName to construct a name with
	      // same base name and extension given by sowImageExt
	      std::string baseName=imageName;
	      baseName=librautils::removeExtension(imageName);

	      PagedImage<float> sowImage(sow.shape(),cgrid.coordinates(), baseName+"."+sowImageExt);

	      // Not sure what this info. is about, and if it is
	      // necessary.  It is present in the SoW image written to
	      // the disk from CASA framework.
	      {
		Record miscinfo;
		miscinfo.define("INSTRUME", "EVLA");
		miscinfo.define("distance", 0.0);
		miscinfo.define("useweightimage", true);
		miscinfo.define("imagingmode", imagingMode);
		sowImage.setMiscInfo(miscinfo);
		sowImage.put(sow);
		sowImage.table().tableInfo().setSubType(casacore::String("SOW"));
	      }
	      //storeArrayAsImage(name+".sumwt", cgrid.coordinates(), sow);
	    }
	  // Convert the skyImage (retrieved in ftm->finalizeToSky()) and
	  // convert it from Feed basis to Stokes basis.
	  StokesImageUtil::To(skyImage, cgrid);
	  {
	    Record miscinfo;
	    miscinfo.define("imagingmode", imagingMode);
	    miscinfo.define("normalization", "NONE");
	    skyImage.table().tableInfo().setSubType(imagingMode);
	    skyImage.setMiscInfo(miscinfo);
	  }
	}
      //MSes are detach for cleaning up when the DataBase object goes
      //out of scope here.
      log_l << "...done" << LogIO::POST;
      rrr[NVIS] = visResampler->getVisGridded();
      rrr[DATA_VOLUME] = visResampler->getDataVolume();
      rrr[MAKEVB_TIME] = getMakeHPGVBTime(visResampler);
    }
  // Looks like AipsError is now derived from std::exception.  Nice.
  // Log, then rethrow so callers see the failure.
  catch (std::exception& stdErr)
    {
      LogIO log_l(LogOrigin("roadrunner","Roadrunner"));
      log_l << stdErr.what() << LogIO::SEVERE << LogIO::POST;
      throw;
    }

  return rrr;
}
