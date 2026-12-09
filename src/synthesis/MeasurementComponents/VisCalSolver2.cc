//# VisCalSolver2.cc: Implementation of generic visibility solving
//# Copyright (C) 1996,1997,1998,1999,2000,2001,2002,2003
//# Associated Universities, Inc. Washington DC, USA.
//#
//# This library is free software; you can redistribute it and/or modify it
//# under the terms of the GNU Library General Public License as published by
//# the Free Software Foundation; either version 2 of the License, or (at your
//# option) any later version.
//#
//# This library is distributed in the hope that it will be useful, but WITHOUT
//# ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
//# FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Library General Public
//# License for more details.
//#
//# You should have received a copy of the GNU Library General Public License
//# along with this library; if not, write to the Free Software Foundation,
//# Inc., 675 Massachusetts Ave, Cambridge, MA 02139, USA.
//#
//# Correspondence concerning AIPS++ should be addressed as follows:
//#        Internet email: aips2-request@nrao.edu.
//#        Postal address: AIPS++ Project Office
//#                        National Radio Astronomy Observatory
//#                        520 Edgemont Road
//#                        Charlottesville, VA 22903-2475 USA
//#

#include <synthesis/MeasurementComponents/VisCalSolver2.h>

#include <msvis/MSVis/VisBuffer.h>

#include <casacore/casa/Arrays/ArrayMath.h>
#include <casacore/casa/Arrays/MaskArrMath.h>
#include <casacore/casa/Arrays/ArrayLogical.h>
#include <casacore/casa/Arrays/ArrayIter.h>
//#include <scimath/Mathematics/MatrixMathLA.h>
#include <casacore/casa/BasicSL/String.h>
#include <casacore/casa/BasicMath/Math.h>
#include <casacore/casa/Utilities/Assert.h>
#include <casacore/casa/Exceptions/Error.h>
#include <casacore/casa/OS/Memory.h>
#include <casacore/casa/OS/Path.h>

#include <sstream>

#include <casacore/casa/Logging/LogMessage.h>
#include <casacore/casa/Logging/LogSink.h>

#define VCS2_PRTLEV 0

namespace casa { //# NAMESPACE CASA - BEGIN

using namespace casacore;


// **********************************************************
//  VisCalSolver2 Implementations
//

VisCalSolver2::VisCalSolver2() :
  SDBs_(NULL),
  ve_(NULL),
  svc_(NULL),
  nPar_(0),
  maxIter_(50),
  chiSq_(0.0),
  chiSqV_(4,0.0),
  lastChiSq_(0.0),dChiSq_(0.0),
  sumWt_(0.0),sumWtV_(4,0.0),nWt_(0),
  cvrgcount_(0),
  par_(), parOK_(), parErr_(), lastPar_(),
  dpar_(), 
  grad_(),hess_(),
  lambda_(2.0),
  optstep_(True),
  doL1_(false),
  L1clamp_(0),
  doRMSThresh_(false),
  RMSThresh_(0),
  nRMSThresh_(0),
  prtlev_(VCS2_PRTLEV)
{
  if (prtlev()>0) std::cout << "VCS2::VCS2()" << std::endl;
}

VisCalSolver2::VisCalSolver2(String solmode, Vector<Float>& rmsthresh) :
  SDBs_(NULL),
  ve_(NULL),
  svc_(NULL),
  nPar_(0),
  maxIter_(50),
  chiSq_(0.0),
  chiSqV_(4,0.0),
  lastChiSq_(0.0),dChiSq_(0.0),
  sumWt_(0.0),sumWtV_(4,0.0),nWt_(0),
  cvrgcount_(0),
  par_(), parOK_(), parErr_(), lastPar_(),
  dpar_(), 
  grad_(),hess_(),
  lambda_(2.0),
  optstep_(True),
  doL1_(false),
  L1clamp_(std::vector<Float>({5e-3, 5e-4, 5e-5})),
  doRMSThresh_(false),
  RMSThresh_(rmsthresh),  // 
  nRMSThresh_(rmsthresh.nelements()),
  prtlev_(VCS2_PRTLEV)
{
  if (prtlev()>0) std::cout << "VCS2::VCS2(solmode)" << std::endl;

  if (solmode.find("L1") != std::string::npos) doL1_=true;
  if (solmode.find("R") != std::string::npos) doRMSThresh_=true;

  if (doRMSThresh_ && nRMSThresh_==0) {
    doRMSThresh_=false;
    //RMSThresh_=Vector<Float>(std::vector<Float>({7.0,5.0,4.0,3.5,3.0,2.8,2.6,2.4,2.2}));
    //nRMSThresh_=RMSThresh_.nelements();
  }

}

VisCalSolver2::~VisCalSolver2() 
{  
  if (prtlev()>0) std::cout << "VCS2::~VCS2()" << std::endl;
}


// New SDBList version
Bool VisCalSolver2::solve(VisEquation& ve, SolvableVisCal& svc, SDBList& sdbs) {

  // If L1 and/or outlier flagging requested, call specialize method
  if (doL1_ || doRMSThresh_)
    return solveL1R(ve,svc,sdbs);

  if (prtlev()>1) std::cout << "VCS2::solve(,,SDBs)" << std::endl;

  /*
  LogSink logsink;
  {
    LogMessage message(LogOrigin("VisCalSolver2", "solve"));
    ostringstream o; o<<"Beginning solve...";
    message.message(o);
    logsink.post(message);
  }
  */
  // Pointers to local ve,svc
  ve_=&ve;
  svc_=&svc;
  SDBs_=&sdbs;

  // Verify that VisEq has the correct svc:
  // TBD?

  // Initialize everything 
  initSolve();

  Vector<Float> steplist(maxIter_+2,0.0);
  Vector<Float> rsteplist(maxIter_+2,0.0);

  // Verify Data's validity for solve w.r.t. baselines available
  //   (this sets parOK() on per-antenna basis (for focusChan)
  //    based on data weights and baseline participation)
  Bool oktosolve = svc_->verifyConstraints(*SDBs_);

  if (oktosolve) {
    
    if (prtlev()>1) std::cout << "First guess:" << std::endl
			 << "amp = " << amplitude(par()) << std::endl
			 << "pha = " << phase(par()) 
			 << std::endl;

    // Iterate solution
    Int iter(0);
    Bool done(False);
    while (!done) {
      
      if (prtlev()>2) std::cout << " Beginning iteration " << iter 
			   << "---------------------------------" << std::endl;
      
      // Differentiate the VB and get current Chi2
      differentiate2();
      chiSquare2();
      if (chiSq()==0.0) {
	std::cout << "CHI2 IS SPURIOUSLY ZERO!*************************************" << std::endl;
	//cout << "R() = " << R() << endl;
	//	cout << "sum(wtmat) = " << sum(wtmat) << endl;
	return False;
      }

      dChiSq() = chiSq()-lastChiSq();

      //      cout << "chi2 = " << chiSq() << " " << dChiSq() << " " << dChiSq()/chiSq() << endl;
      
      // Continuue if we haven't converged
      if (!converged()) {
	
	if (dChiSq()<=0.0) {
	  // last step was good...
	  lastChiSq()=chiSq();
	  
	  // so accumulate new grad/hess...
	  accGradHess2();
	  
	  //...and adjust lambda downward
	  //	lambda()/=2.0;
	  //	lambda()=0.8;
	  lambda()=1.0;
	}
	else {
	  //	  cout << "reverting..." << chiSq() << " " << dChiSq() << " (" << iter << ")" << endl;
	  // last step was bad, revert to previous 
	  revert();
	  //...with a larger lambda
	  //	lambda()*=4.0;
	  lambda()=1.0;
	}
	
	// Solve for the parameter step
	solveGradHess();
	
	// Remember curr pars
	lastPar()=par();

	// Refine the step size by exploring chi2 in the
	//  gradient direction
	if (optstep_) //  && cvrgcount_>=3)
	  optStepSize2();
	
	// Update current parameters (saves a copy of them)
	updatePar();


	steplist(iter)=max(amplitude(dpar()));
	rsteplist(iter)=max(amplitude(dpar())/amplitude(par()));

      }
      else {
	// Convergence means we're done!
	done=True;

	if (prtlev()>0) {
	  std::cout << "par()=" << par() << std::endl;
	}


	/*
	cout << " good pars=" << ntrue(parOK())
	     << " iterations=" << iter << endl
	     << " steps=" << steplist(IPosition(1,0),IPosition(1,iter)) 
	     << endl
	     << " rsteps=" << rsteplist(IPosition(1,0),IPosition(1,iter)) 
	     << endl;
	*/   

	// Get parameter errors:
	accGradHess2();
	getErrors();

	// Return, signaling success if at least 1 good solution
	return (ntrue(parOK())>0);
	
      }
      
      // Escape iteration loop via iteration limit
      if (iter==maxIter()) {
	std::cout << "Reached iteration limit: " << iter << " iterations.  " << std::endl;
	//	cout << " good pars = " << ntrue(parOK())
	//	     << "  steps = " << steplist
	//	     << endl;
	done=True;
      }
      
      // Advance iteration counter
      iter++;
    }
    
  }
  else {
    std::cout << " Insufficient unflagged antennas to proceed with this solve." << std::endl;
  }

  return False;
    
}

// New L1(R)-capable version
Bool VisCalSolver2::solveL1R(VisEquation& ve, SolvableVisCal& svc, SDBList& sdbs) {

  if (prtlev()>1) std::cout << "VCS2::solve(,,SDBs)" << std::endl;

  /*
  LogSink logsink;
  {
    LogMessage message(LogOrigin("VisCalSolver2", "solve"));
    ostringstream o; o<<"Beginning solve...";
    message.message(o);
    logsink.post(message);
  }
  */
  // Pointers to local ve,svc
  ve_=&ve;
  svc_=&svc;
  SDBs_=&sdbs;

  // Verify that VisEq has the correct svc:
  // TBD?

  // Initialize everything 
  initSolve();

  Vector<Float> steplist(maxIter_+2,0.0);
  Vector<Float> rsteplist(maxIter_+2,0.0);

  // Verify Data's validity for solve w.r.t. baselines available
  //   (this sets parOK() on per-antenna basis (for focusChan)
  //    based on data weights and baseline participation)
  Bool oktosolve = svc_->verifyConstraints(*SDBs_);

  if (oktosolve) {
    
    // Tweak guess in L1 case, to avoid degeneracy...
    if (doL1_)
      par()*=Complex(1.0001,0.0);
  
    if (prtlev()>1) std::cout << "First guess:" << std::endl
			 << "amp = " << amplitude(par()) << std::endl
			 << "pha = " << phase(par()) 
			 << std::endl;

    // Iterate solution
    Int iter(0);
    Bool done(False);
    Bool applyWorkingFlags(false);
    Int L1iter(0), IRiter(0);
    while (!done) {
      
      if (prtlev()>2) std::cout << " Beginning iteration " << iter 
			   << "---------------------------------" << std::endl;
      
      // Differentiate the VB and get current Chi2
      differentiate2();

      if (doRMSThresh_ && applyWorkingFlags) {
	SDBs_->updateWorkingFlags();
	applyWorkingFlags=false;   // must be explicitly triggered below
      }

      // Set up working weights
      if (doL1_)
	SDBs_->updateWorkingWeights(doL1_,L1clamp_(L1iter));
      else
	SDBs_->updateWorkingWeights(false);


      chiSquare2();
      if (chiSq()==0.0) {
	std::cout << "CHI2 IS SPURIOUSLY ZERO!*************************************" << std::endl;
	//cout << "R() = " << R() << endl;
	//	cout << "sum(wtmat) = " << sum(wtmat) << endl;
	return False;
      }

      dChiSq() = chiSq()-lastChiSq();

      //cout << "iter=" << iter << " X2=" << chiSq() << " dX2=" << dChiSq() << " dX2/X2=" << dChiSq()/chiSq(); // << endl;
      
      // Continuue if we haven't converged
      if (!converged()) {
	
	//if (dChiSq()<=0.0) {
	if (true || dChiSq()<=0.0) {
	  // last step was good...
	  lastChiSq()=chiSq();
	  
	  // so accumulate new grad/hess...
	  accGradHess2();
	  
	  //...and adjust lambda downward
	  //	lambda()/=2.0;
	  //	lambda()=0.8;
	  lambda()=1.0;
	}
	else {
	  //	  cout << "reverting..." << chiSq() << " " << dChiSq() << " (" << iter << ")" << endl;
	  // last step was bad, revert to previous 
	  revert();
	  //...with a larger lambda
	  //	lambda()*=4.0;
	  lambda()=1.0;
	}
	
	// Solve for the parameter step
	solveGradHess();
	
	// Remember curr pars
	lastPar()=par();

	// Refine the step size by exploring chi2 in the
	//  gradient direction
	if (optstep_ && !doL1_) //  && cvrgcount_>=3)
	  optStepSize2();
	
	// Update current parameters (saves a copy of them)
	updatePar();

	steplist(iter)=max(amplitude(dpar()));
	rsteplist(iter)=max(amplitude(dpar())/amplitude(par()));

	//cout << "  rstep=" << rsteplist(iter) << endl;

      }
      else {

	// Convergence means we're done, NOMINALLY
	done=True;

	// Override convergence if we need to solve again with
	//  revised weight/flag conditions for robustness
	if (doL1_ && L1iter<Int(L1clamp_.nelements())-1) {
	  //cout << "*~*~*~*~*~*~* Converged w/ L1clamp = " << L1clamp_(L1iter) << " *~*~*~*~*~*~*~*~*~*~*~*~*~*~*~*~*" << endl;
	  done=false;
	  ++L1iter;
	  iter=-1;
	  cvrgcount_=0;
	  lastChiSq()=DBL_MAX;
	}
	else if (doRMSThresh_ && IRiter<nRMSThresh_) {
	  //cout << "*~*~*~*~*~*~* Applying RMSThresh = " << RMSThresh_(IRiter) << " *~*~*~*~*~*~*~*~*~*~*~*~*~*~*~*~*" << endl;
	  RMSThresh(IRiter);
	  ++IRiter;
	  applyWorkingFlags=true;  // force apply of the RMSThresh'd flags at the top of loop _after_ differentiation
	  done=false;
	  L1iter=0;
	  iter=-1;
	  cvrgcount_=0;
	  lastChiSq()=DBL_MAX;
	}

	// If still done (robustness options absent or exhausted), escape solve loop
	if (done) {

	  if (prtlev()>0) {
	    std::cout << "par()=" << par() << std::endl;
	  }

	  /*
	  cout << " good pars=" << ntrue(parOK())
	       << " iterations=" << iter << endl
	       << " steps=" << steplist(IPosition(1,0),IPosition(1,iter)) 
	       << endl
	       << " rsteps=" << rsteplist(IPosition(1,0),IPosition(1,iter)) 
	       << endl;
	  */

	  // Get parameter errors:
	  accGradHess2();
	  getErrors();
	  
	  // Return, signaling success if at least 1 good solution
	  return (ntrue(parOK())>0);
	}

      }  // converged?
      
      // Escape iteration loop via iteration limit
      if (iter==maxIter()) {
	std::cout << "Reached iteration limit: " << iter << " iterations.  " << std::endl;
	//	cout << " good pars = " << ntrue(parOK())
	//	     << "  steps = " << steplist
	//	     << endl;
	done=True;
      }
      
      // Advance iteration counter
      iter++;
    }
    
  }
  else {
    std::cout << " Insufficient unflagged antennas to proceed with this solve." << std::endl;
  }

  return False;
    
}
  
void VisCalSolver2::initSolve() {
    
  if (prtlev()>2) std::cout << " VCS2::initSolve()" << std::endl;

  // Get total number of cal parameters from svc info
  nPar()=svc().nTotalPar();

  if (prtlev()>2)
    std::cout << "  Total parameters in solve: " << nPar() << std::endl;

  // Chi2 and weights
  chiSq()=0.0;
  lastChiSq()=DBL_MAX;
  dChiSq()=0.0;
    
  sumWt()=0.0;
  nWt()=0;

  // Link up svc's internal pars with local reference
  //   (only if shape is correct)

  if (svc().solveCPar().nelements()==uInt(nPar())) {
    par().reference(svc().solveCPar().reform(IPosition(1,nPar())));
    parOK().reference(svc().solveParOK().reform(IPosition(1,nPar())));
    parErr().reference(svc().solveParErr().reform(IPosition(1,nPar())));
  }
  else
    throw(AipsError("Solver and SVC cannot synchronize parameters."));

  // Pars

  dpar().resize(nPar());
  dpar()=0.0;

  lastPar().resize(nPar());

  // Gradient and Hessian
  grad().resize(nPar());
  grad()=0.0;

  hess().resize(nPar());
  hess()=0.0;

  // Levenberg-Marquardt factor
  lambda()=2.0;

  // Convergence anticipation
  cvrgcount_=0;

}

void VisCalSolver2::residualate2() {

  //  if (prtlev()>2) cout << "   VCS2::residualate()" << endl;

  // For now, just use ve.diffResid, until we have
  //  implemented focuschan-aware trial corrupt in SVC
  //  (this will hurt performance a bit)

  for (Int isdb=0;isdb<sdbs().nSDB();++isdb) 
    ve().differentiate(sdbs()(isdb));
}

void VisCalSolver2::differentiate2() {

  if (prtlev()>2) std::cout << "  VCS2::differentiate(SDB version)" << std::endl;

  // TBD:  Should this be packaged in the SolveDataBuffer such
  //  that is could be called there with a reference to the svc()?
  //  Eg:
  //  sdbs().differentiate(svc());  // an aggregate method in SDBList
  //   ...which then does:
  //      svc.differentiate(this)  (for each SDB)
  //
  //  also consider whether VE is in the loop here?
  //
  //  (don't wind this up in a way that makes it harder to extend....)

  // Delegate to VisEquation
  for (Int isdb=0;isdb<sdbs().nSDB();++isdb)
    ve().differentiate(sdbs()(isdb));

}

void VisCalSolver2::chiSquare2() {

  if (prtlev()>2) std::cout << "   VCS2::chiSquare(SDB version)" << std::endl;

  // TBD: per-ant/bln chiSq?

  chiSq()=0.0;
  chiSqV()=0.0;
  sumWt()=0.0;
  sumWtV()=0.0;
  nWt()=0;

  Cube<Complex> R;

  // Loop over SDBs
  for (Int isdb=0;isdb<sdbs().nSDB();++isdb) {

    // Current SDB
    SolveDataBuffer& sdb(sdbs()(isdb));
    R.reference(sdb.residuals());

    // _const_ access to working flags and weights
    const Cube<Bool>& wFC(sdb.const_workingFlagCube());
    const Cube<Float>& wWS(sdb.const_workingWtSpec());

    // Shapes for iteration
    IPosition shR(R.shape());
    Int nCorr=shR(0);
    Int nChan=shR(1);
    Int nRow=shR(2);

    // Simple indexed accumulation of chiSq
    //  TBD: optimize w.r.t. indexing?
    Double chisq0(0.0);
    for (Int irow=0;irow<nRow;++irow) { 
      if (!sdb.flagRow()(irow)) {
	for (Int ich=0;ich<nChan;++ich) {
	  for (Int icorr=0;icorr<nCorr;++icorr) {
	    //if (!sdb.residFlagCube()(icorr,ich,irow)) {    // OLD: residFlagCube
	    const Bool& fl(wFC(icorr,ich,irow));             // NEW: workingFlagCube  CORRECT?
	    if (!fl) {      
	      const Float& wt(wWS(icorr,ich,irow));
	      if (wt>0.0) {
		Complex& Ri(R(icorr,ich,irow));

		// This element's contribution
		chisq0=Double(wt*real(Ri*conj(Ri)));  //  cf:  square(abs(R))?  

		// Accumulate per-corr
		chiSqV()(icorr)+=chisq0;
		sumWtV()(icorr)+=wt;
		nWt()++;
	      }	 // wt>0     
	    } // !flag
	  } // icorr
	} // ich
      } // !flagRow
    } // irow

  } // isdb

  //cout << "chiSqV() = " << chiSqV() << endl;

  // Totals over corrs
  chiSq()=sum(chiSqV());  
  sumWt()=sum(sumWtV());  

}

// RMS calculation (for thresholding)
void VisCalSolver2::RMSThresh(Int RejIter) {

  if (prtlev()>2) std::cout << "   VCS2::RMS(SDB version)" << std::endl;

  const Float threshold(RMSThresh_(RejIter));
  Bool dolog=(RejIter==nRMSThresh_-1);

  // TBD: per-ant/bln chiSq?

  Int nCorr=sdbs().nCorrelations();
  Vector<Double> xxV(nCorr,0.0);
  Vector<Double> sWtV(nCorr,0.0);

  Cube<Complex> R;

  // Loop over SDBs
  for (Int isdb=0;isdb<sdbs().nSDB();++isdb) {

    // Current SDB
    SolveDataBuffer& sdb(sdbs()(isdb));
    R.reference(sdb.residuals());

    // Shapes for iteration
    IPosition shR(R.shape());
    Int nCorr=shR(0);
    Int nChan=shR(1);
    Int nRow=shR(2);

    const Cube<Bool>& wFC(sdb.const_workingFlagCube());

    // Simple indexed accumulation of XX
    Double xx0(0.0);
    for (Int irow=0;irow<nRow;++irow) { 
      if (!sdb.flagRow()(irow)) {
	for (Int ich=0;ich<nChan;++ich) {
	  for (Int icorr=0;icorr<nCorr;++icorr) {
	    if (!wFC(icorr,ich,irow)) { 
	      Float& wt(sdb.infocusWtSpec()(icorr,ich,irow));
	      if (wt>0.0) {
		Complex& Ri(R(icorr,ich,irow));
		
		// This element's contribution
		xx0=Double(wt*real(Ri*conj(Ri)));  //  cf:  square(abs(R))?  
		
		// Accumulate per-corr
		xxV(icorr)+=xx0;
		sWtV(icorr)+=wt;
	      }	 // wt>0     
	    } // !flag
	  } // icorr
	} // ich
      } // !flagRow
    } // irow
    
  } // isdb

  Vector<Float> rmsV(nCorr,0.0);
  for (Int icorr=0;icorr<nCorr;++icorr) {
    if (sWtV(icorr)>0.0)
      rmsV(icorr)=Float(sqrt(xxV(icorr)/sWtV(icorr)));
  }

  // Now Apply the threshold

  LogIO logsink;

  // Loop over SDBs
  for (Int isdb=0;isdb<sdbs().nSDB();++isdb) {

    // Current SDB
    SolveDataBuffer& sdb(sdbs()(isdb));
    R.reference(sdb.residuals());

    // Initialize wFC afresh
    sdb.workingFlagCube().resize(0,0,0);
    sdb.workingFlagCube().assign(sdb.residFlagCube());

    // Shapes for iteration
    IPosition shR(R.shape());
    Int nCorr=shR(0);
    Int nChan=shR(1);
    Int nRow=shR(2);

    for (Int irow=0;irow<nRow;++irow) { 
      if (!sdb.flagRow()(irow)) {
	for (Int ich=0;ich<nChan;++ich) {
	  for (Int icorr=0;icorr<nCorr;++icorr) {
	    if (!sdb.residFlagCube()(icorr,ich,irow)) { 
	      Float& wt(sdb.infocusWtSpec()(icorr,ich,irow));
	      if (wt>0.0) {
		Float Ra(abs(R(icorr,ich,irow)));
		if (Ra>(threshold*rmsV(icorr))) {
		  sdb.workingFlagCube()(icorr,ich,irow)=true;
		  //sdb.workingWtSpec()(icorr,ich,irow)=0.0;
		  
		  if (dolog) // only on last go-round, report what baselines have been flagged
		    logsink << "Rejected outlier at: " << MVTime(sdb.time()(irow)/C::day).string(MVTime::YMD,7)
			    << " spw=" << sdb.spectralWindow()(irow) 
			    << " BL=" << sdb.antenna1()(irow) << "-" << sdb.antenna2()(irow)
			    << " corr=" << icorr
			    << ":  residual=" << Ra/rmsV(icorr) << "sigma" << " (threshold=" << threshold << ")" << LogIO::POST;

		}
	      }	 // wt>0     
	    } // !flag
	  } // icorr
	} // ich
      } // !flagRow
    } // irow
    
  } // isdb

}



Bool VisCalSolver2::converged() {

  if (prtlev()>2) std::cout << "    VCS2::converged()" << std::endl;

  // Change in chi2
  dChiSq() = chiSq()-lastChiSq();
  Float fChiSq(dChiSq()/chiSq());

  // Consider convergence if chi2 decreases...
  //  if (dChiSq()<=0.0) {
  if (fChiSq<=0.001) {

    // ...and the change is small:
    if (abs(dChiSq()) < 0.1*chiSq()) {
      ++cvrgcount_;

      //      if (cvrgcount_==2) lambda()=2.0;

    }
    
    if (prtlev()>0)
      std::cout << "     Good: chiSq=" << chiSq()
	   << " dChiSq=" << dChiSq()
	   << " fChiSq=" << dChiSq()/chiSq()
	   << " cvrgcnt=" << cvrgcount_
	   << " lambda=" << lambda()
	   << std::endl;


    // Five such steps we believe we have converged!
    if (cvrgcount_>5)
      return True;
     
  }
  else {
    // (chi2 increased)

    // If a large increase, don't anticipate yet
    if (abs(dChiSq()) > 0.1*chiSq())
      cvrgcount_=0;
    else {
      // anticipate a little less if upward change is small
      //  TBD:  is this right?
      --cvrgcount_;
      cvrgcount_=max(cvrgcount_,0);  // never less than zero
    }

    if (prtlev()>0)
      std::cout << "     Bad:  chiSq=" << chiSq()
	   << " dChiSq=" << dChiSq()
	   << " fChiSq=" << dChiSq()/chiSq()
	   << " cvrgcnt=" << cvrgcount_
	   << " lambda=" << lambda()
	   << std::endl;


  }

  // Not yet converged
  return False;

}

void VisCalSolver2::accGradHess2() {

  if (prtlev()>2) std::cout << "     VCS2::accGradHess(SDB version)" << std::endl;

  grad()=0.0;
  hess()=0.0;

  Cube<Complex> R;
  Array<Complex> dR;

  // Loop over SDBs
  for (Int isdb=0;isdb<sdbs().nSDB();++isdb) {

    // Current SDB
    SolveDataBuffer& sdb(sdbs()(isdb));

    R.reference(sdb.residuals());
    dR.reference(sdb.diffResiduals());
    
    const Cube<Float>& wWS(sdb.const_workingWtSpec());
    const Cube<Bool>& wFC(sdb.const_workingFlagCube());

    IPosition dRip(dR.shape());
    
    Int nRow(dRip(3));
    Int nChan(dRip(2));
    Int nParPerAnt(dRip(1));   // pars per antenna
    Int nCorr(dRip(0));

    // Simple indexed accumulation
    for (Int irow=0;irow<nRow;++irow) {
      if (!sdb.flagRow()(irow)) {
	Int a1i= nParPerAnt*sdb.antenna1()(irow);
	Int a2i= nParPerAnt*sdb.antenna2()(irow);
	for (Int ichan=0;ichan<nChan;++ichan) {
	  for (int icorr=0;icorr<nCorr;++icorr) {
	    //if (!sdb.residFlagCube()(icorr,ichan,irow)) {  // OLD: residFlagCube
	    const Bool& fl(wFC(icorr,ichan,irow));             // NEW: workingFlagCube  CORRECT?
	    if (!fl) {      
	      const Float& wt(wWS(icorr,ichan,irow));
	      if (wt>0.0) {
		Complex& Ri(R(icorr,ichan,irow));
		for (Int ipar=0;ipar<nParPerAnt;++ipar) {

		  // Accumulate grad and hess for this icorr,ichan,irow,ipar
		  // for a1:
		  Complex& dR1(dR(IPosition(5,icorr,ipar,ichan,irow,0)));
		  grad()(a1i+ipar)+= DComplex(wt*(Ri*conj(dR1)));
		  hess()(a1i+ipar)+= Double(wt*real(dR1*conj(dR1)));
		  // for a2:
		  Complex& dR2(dR(IPosition(5,icorr,ipar,ichan,irow,1)));
		  grad()(a2i+ipar)+= DComplex(wt*(dR2*conj(Ri)));
		  hess()(a2i+ipar)+= Double(wt*real(dR2*conj(dR2)));

		} // ipar
	      } // wt>0
	    } // !flag
	  } // icorr
	} // ichan
      } // !flagRow
    } // irow

  } // isdb

  if (prtlev()>4) {  // grad, hess
    std::cout << "      grad= " << grad() << std::endl;
    std::cout << "      hess= " << hess() << std::endl;
  }    

}

void VisCalSolver2::revert() {

  if (prtlev()>2) std::cout << "     VCS2::revert()" << std::endl;

  // Recall the last decent parameter set
  //  TBD: the OK flag?
  par()=lastPar();

}

void VisCalSolver2::solveGradHess() {

  if (prtlev()>2) std::cout << "      VCS2::solveGradHess()" << std::endl;

  // TBD: explicit option to avoid lmfact?
  // TBD: pointer (or MaskedArray?) optimization?

  Double lmfact(1.0+lambda());

  lmfact=2.0;

  dpar()=Complex(0.0);
  for (Int ipar=0; ipar<nPar(); ipar++) {
    if ( parOK()(ipar) && hess()(ipar)!=0.0) {
      // good hess for this par:
      dpar()(ipar) = grad()(ipar)/hess()(ipar);
      dpar()(ipar)/=lmfact;
    }
    else {
      dpar()(ipar)=0.0; 
      parOK()(ipar)=False;
    }
  }
  
  // Negate (so updatePar() can _add_)
  dpar()*=Complex(-1.0f);

}

void VisCalSolver2::updatePar() {

  if (prtlev()>2) std::cout << "       VCS2::updatePar()" << std::endl;

  //  if (prtlev()>4) cout << "        old =" << par() << endl;

  //  if (prtlev()>4) cout << "        dpar=" << dpar() << endl;



  // Tell svc to update the par 
  //   (permits svc() to condition the current solutions)
  svc().updatePar(dpar());

  if (prtlev()>4) {
    std::cout << "        abs(dpar()) = " << amplitude(dpar()) << std::endl;
    std::cout << "        new amp = " << amplitude(par()) << std::endl
	 << "            pha = " << phase(par()) << std::endl;
  }

}


void VisCalSolver2::optStepSize2() {

  if (prtlev()>2) std::cout << "  VCS2::optStepSize2(SDB version)" << std::endl;

  Vector<Double> x2(3,-999.0);
  Float step(1.0);
  
  // Starting point is curr chiSq
  x2(0)=chiSq();

  // take nominal step
  par()+=dpar();  
  residualate2();
  chiSquare2();
  x2(1)=chiSq();

  // If nominal step is an improvement...
  if (x2(1)<x2(0)) {

    // ...double step size until x2 starts increasing
    par()=dpar(); par()*=Complex(2.0*step); par()+=lastPar();
    residualate2();
    chiSquare2();
    x2(2)=chiSq();
    if (prtlev()>4)
      std::cout <<   "  down:    " << step << " " << x2-x2(0) << LogicalArray(x2>=x2(0)) <<std::endl;
    while (x2(2)<x2(1)) {    //  && step<4.0) {
      step*=2.0;
      par()=dpar(); par()*=Complex(2.0*step); par()+=lastPar();
      residualate2();
      chiSquare2();
      x2(1)=x2(2);
      x2(2)=chiSq();
      if (prtlev()>4)
	std::cout << "  stretch: " << step << " " << x2-x2(0) << LogicalArray(x2>=x2(0)) <<std::endl;

    }
  }
  // else nominal step too big, so...
  else {

    // ... contract by halves until we bracket a minimum
    step*=0.5;
    par()=dpar(); par()*=Complex(step); par()+=lastPar();
    residualate2();
    chiSquare2();
    x2(2)=x2(1);
    x2(1)=chiSq();
    if (prtlev()>4)
      std::cout <<   "  up:       " << step << " " << x2-x2(0) << LogicalArray(x2>=x2(0)) <<std::endl;
    while (x2(1)>x2(0)) { //  && step>0.125) {
      step*=0.5;
      par()=dpar(); par()*=Complex(step); par()+=lastPar();
      residualate2();
      chiSquare2();
      x2(2)=x2(1);
      x2(1)=chiSq();
      if (prtlev()>4)
	std::cout << "  contract: " << step << " " << x2-x2(0) << LogicalArray(x2>=x2(0)) <<std::endl;
    }

  }

  // At this point   x2(0) > x2(1) < x2(2), so 
  //   calculate (quadratic) step optimization factor
  Double optfactor(0.0);
  Double optn(x2(2)-x2(1));
  Double optd(x2(0)-2*x2(1)+x2(2));
	      
  if (abs(optd)>0.0)
    optfactor=Double(step)*(1.5-optn/optd);
  
  /*  
    cout << "Optimization: " 
       << step << " " 
       << optfactor << " "
       << x2 << " "
       << "(" << min(amplitude(lastPar())) << ") "
       << max(amplitude(dpar())/amplitude(lastPar()))*180.0/M_PI << " ";
  */


  if (prtlev()>4) std::cout << "   optfactor=" << optfactor << std::endl;


  par()=lastPar();
  
  // Adjust step by the optfactor
  if (optfactor>0.0)
    dpar()*=Complex(optfactor);

  /*
  cout << max(amplitude(dpar())/amplitude(lastPar()))*180.0/M_PI
       << endl;
  */
}

void VisCalSolver2::getErrors() {

  // Number of *REAL* dof
  //  Int nDOF=2*(nWt()-ntrue(parOK()));  // !!!! this is zero for 3 antennas!
  Int nDOF=max(2*(nWt()-ntrue(parOK())), 1u);

  Double k2=chiSq()/Double(nDOF);

  parErr()=0.0;
  for (Int i=0;i<nPar();++i) 
    if (hess()(i)>0.0) {
      parErr()(i)=1.0/sqrt(hess()(i)/k2/2.0);   // 2 is from def of Hess!
    }


  if (prtlev()>4) {

    std::cout << "ChiSq  = " << chiSq() << std::endl;
    std::cout << "ChiSqV = " << chiSqV() << std::endl;
    std::cout << "sumWt  = " << sumWt() << std::endl;
    std::cout << "nWt    = " << nWt()
	 << "; nPar() = " << nPar() 
	 << "; nParOK = " << ntrue(parOK())
	 << "; nDOF = " << nDOF 
	 << std::endl;
    
    std::cout << "rChiSq = " << k2 << std::endl;
    std::cout << "max(dpar) = " << max(amplitude(dpar())) << std::endl;
    std::cout << "Amplitudes = " << amplitude(par()) << std::endl;
    std::cout << "Errors     = " << parErr() << std::endl;
    //    cout << "Errors = " << mean(parErr()(parOK())) << endl;
    
  }
}


} //# NAMESPACE CASA - END

