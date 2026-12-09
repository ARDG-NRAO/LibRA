// -*- C++ -*-
// # mssplit.cc
// # Copyright (C) 2021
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

#include <mssplit.h>


void showTableCache()
{
  const TableCache& cache = PlainTable::tableCache();
  Vector<String> lockedTables = cache.getTableNames();

  Int n=lockedTables.nelements();
  if(n > 0)
    std::cout << std::endl << "####WARNING!!!!: The Table Cache has the following " << n << " entries:"  << std::endl;
  
  for (Int i=0; i<n; ++i) 
    std::cout << "    " << i << ": \"" <<  lockedTables(i) << "\"" << std::endl;
}


void printBaselineList(Matrix<Int> list,std::ostream& os)
{
  os << "Baselines = ";
  IPosition shp=list.shape();
  for(Int j=0;j<shp(1);j++)
    {
      for(Int i=0;i<shp(0);i++)
	os << list(i,j) << " ";
      os << std::endl << "            " ;
    }
  os << std::endl;
}


void printInfo(casacore::MSSelection& msSelection)
{
  std::cout << "Ant1         = " << msSelection.getAntenna1List() << std::endl;
  std::cout << "Ant2         = " << msSelection.getAntenna2List() << std::endl;
  //  cout << "Baselines    = " << msSelection.getBaselineList() << endl;
  std::cout << "Field        = " << msSelection.getFieldList()    << std::endl;
  std::cout << "SPW          = " << msSelection.getSpwList()      << std::endl;
  std::cout << "Chan         = " << msSelection.getChanList(NULL,1,True)     << std::endl;
  std::cout << "Freq         = " << msSelection.getChanFreqList(NULL,True)     << std::endl;
  std::cout << "Scan         = " << msSelection.getScanList()     << std::endl;
  std::cout << "StateObsMode = " << msSelection.getStateObsModeList()     << std::endl;
  std::cout << "Array        = " << msSelection.getSubArrayList() << std::endl;
  std::cout << "Time         = " << msSelection.getTimeList()     << std::endl;
  std::cout << "UVRange      = " << msSelection.getUVList()       << std::endl;
  std::cout << "UV in meters = " << msSelection.getUVUnitsList()  << std::endl;
  std::cout << "DDIDs(Poln)  = " << msSelection.getDDIDList()     << std::endl;
  std::cout << "DDIDs(SPW)   = " << msSelection.getSPWDDIDList()     << std::endl;
  std::cout << "PolMap       = "; for(auto m : msSelection.getPolMap()) std::cout << m.first << " " << m.second << std::endl;std::cout << std::endl;
  std::cout << "CorrMap       = "; for(auto m : msSelection.getCorrMap()) std::cout << m.first << " " << m.second << std::endl;std::cout << std::endl;
  //  cout << "CorrMap      = " << msSelection.getCorrMap( )     << endl;
  std::cout << "StateList    = " << msSelection.getStateObsModeList() << std::endl;
  std::cout << "ObservationIDList    = " << msSelection.getObservationList() << std::endl;
  //  printBaselineList(msSelection.getBaselineList(),cout);
}


void MSSplit_func(const std::string& MSNBuf, const std::string& OutMSBuf, const bool& deepCopy, const std::string& fieldStr,
		 const std::string& timeStr, const std::string &spwStr, const std::string& baselineStr,
		 const std::string& uvdistStr, const std::string& taqlStr, const std::string& scanStr,
		 const std::string& arrayStr, const std::string& polnStr, const std::string& stateObsModeStr,
		 const std::string& observationStr)

{
  //
  // Make a new scope, outside of which there should be no tables left open.
  //
  {
    // try
    //   {
	MS ms(MSNBuf,TableLock(TableLock::AutoNoReadLocking)),selectedMS(ms);
	//
	// Setup the MSSelection thingi
	//
    
	MSInterface msInterface(ms);
	casacore::MSSelection msSelection;
	casacore::MSSelectionLogError mssLEA,mssLES;
	msSelection.setErrorHandler(casacore::MSSelection::ANTENNA_EXPR, &mssLEA);
	msSelection.setErrorHandler(casacore::MSSelection::STATE_EXPR, &mssLES);

    	// msSelection.reset(ms,MSSelection::PARSE_NOW,
    	// 			timeStr,baselineStr,fieldStr,spwStr,
    	// 			uvdistStr,taqlStr,polnStr,scanStr,arrayStr,
    	// 			stateObsModeStr,observationStr);
    	msSelection.reset(msInterface,MSSelection::PARSE_NOW,
    			  timeStr,baselineStr,fieldStr,spwStr,
    			  uvdistStr,taqlStr,polnStr,scanStr,arrayStr,
    			  stateObsModeStr,observationStr);
    	// TableExprNode ten=msSelection.toTableExprNode(&msInterface);
    	// cerr << "TEN rows = " << ten.nrow() << endl;
    	printInfo(msSelection);
	
    	if (!msSelection.getSelectedMS(selectedMS))
    	  {
    	    std::cerr << "###Informational:  Nothing selected.  ";
    	    if (OutMSBuf != "")
    	      std::cout << "New MS not written." << std::endl;
    	    else
    	      std::cout << std::endl;
    	  }
    	else
    	  if (OutMSBuf != "")
	    {
	      if (deepCopy) selectedMS.deepCopy(OutMSBuf,Table::New);
	      else          selectedMS.rename(OutMSBuf,Table::New);
	    }
    	std::cerr << "Number of selected rows: " << selectedMS.nrow() << std::endl;
      }
    // catch (MSSelectionError& x)
    //   {
    // 	cerr << "###MSSelectionError: " << x.getMesg() << endl;
    //   }
    //
    // Catch any exception thrown by AIPS++ libs.  Do your cleanup here
    // before returning to the UI (if you choose to).  Without this, all
    // exceptions (AIPS++ or otherwise) are caught in the default
    // exception handler (which is installed by the CLLIB as the
    // clDefaultErrorHandler).
    //
    // catch (AipsError& x)
    //   {
    // 	cerr << "###AipsError: " << x.getMesg() << endl;
    // 	restartUI=True;
    //   }
  //}
  //  showTableCache();
}
