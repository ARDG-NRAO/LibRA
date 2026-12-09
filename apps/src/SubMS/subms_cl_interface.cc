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


#include <parafeed.h>
#include <subms.h>


//
//-------------------------------------------------------------------------
//
#define RestartUI(Label)  {if(clIsInteractive()) {goto Label;}}
//#define RestartUI(Label)  {if(clIsInteractive()) {clRetry();goto Label;}}
//

void UI(bool restart, int argc, char **argv, bool interactive, std::string& MSNBuf, std::string& OutMSBuf,
	std::string& WhichColStr,int& deepCopy,std::string& fieldStr, std::string& timeStr,
	std::string& spwStr, std::string& baselineStr,std::string& scanStr, std::string& arrayStr,
	std::string& uvdistStr,std::string& taqlStr,float& integ,int& chanStep,std::string& combineStr,
	std::string& corrStr,std::string& intentStr,std::string& obsStr)
{
  clSetPrompt(interactive);

  if (!restart)
    {
      BeginCL(argc,argv);
      clInteractive(0);
    }
  //else
  // clRetry();
  try
    {
      int i;
      // can't init the follwoing; otherwise, the values passed through the non-interactive UI would be reset.
      //MSNBuf=OutMSBuf=timeStr=baselineStr=uvdistStr=scanStr=arrayStr="";
      i=1;clgetSValp("ms", MSNBuf,i);  
      i=1;clgetSValp("outms",OutMSBuf,i);  
      clgetFullValp("datacolumn",WhichColStr);
      //      i=1;clgetIValp("deepcopy",deepCopy,i);
      clgetFullValp("field",fieldStr);
      clgetFullValp("time",timeStr);  
      i=1;clgetFValp("integ",integ,i);
      clgetFullValp("spw",spwStr);  
      clgetFullValp("baseline",baselineStr);  
      clgetFullValp("scan",scanStr);  
      clgetFullValp("array",arrayStr);  
      clgetFullValp("uvdist",uvdistStr);
      dbgclgetFullValp("taql",taqlStr);
      i=1;clgetIValp("chanstep",chanStep,i);
      clgetFullValp("combine",combineStr);
      clgetFullValp("correlation",corrStr);
      clgetFullValp("intent",intentStr);
      clgetFullValp("observation",obsStr);
      clSetOptions("datacolumn", {"data","model","corrected","all","(a list of comma-separated names)"});

      EndCL();

      // do some input parameter checking now.
      std::string mesgs;

      if (MSNBuf=="")
       mesgs += "Input MS name not set.\n";
      if (OutMSBuf=="")
       mesgs += "Output MS name not set.\n";

      if (mesgs != "")
       clThrowUp(mesgs,"###Fatal", CL_FATAL);
    }
  catch (clError& x)
    {
       x << x << std::endl;
      if (x.Severity() == CL_FATAL) {throw;} // Re-throw instead of exit - allows proper exception handling
    }

}
//
//-------------------------------------------------------------------------
//
#ifndef SUBMS_LIBRARY_BUILD
int main(int argc, char **argv)
{
  //
  //---------------------------------------------------
  //
  //  MSSelection msSelection;
  std::string MSNBuf,OutMSBuf,WhichColStr="data",fieldStr="*",timeStr,spwStr="*",
    baselineStr,uvdistStr, taqlStr,scanStr,arrayStr,corrStr,combineStr,intentStr,obsStr;
  int deepCopy=0;
  int chanStep=1;
  bool restartUI=false;;
  float integ=-1;
 RENTER:// UI re-entry point.
  //
  //---------------------------------------------------
  //
  try
    {
      MSNBuf=OutMSBuf=WhichColStr=fieldStr=timeStr=spwStr=baselineStr=uvdistStr=
	taqlStr=scanStr=corrStr=arrayStr=combineStr=intentStr=obsStr="";
      WhichColStr="data"; fieldStr="*"; spwStr="*";
      deepCopy=0;
      chanStep=1;
      bool interactive = true;

      UI(restartUI,argc, argv, interactive, MSNBuf,OutMSBuf, WhichColStr, deepCopy,
	 fieldStr,timeStr,spwStr,baselineStr,scanStr,arrayStr,uvdistStr,taqlStr,integ,
	 chanStep,combineStr,corrStr,intentStr,obsStr);
      restartUI = false;

      SubMS_func(MSNBuf,OutMSBuf, WhichColStr, deepCopy,
		 fieldStr,timeStr,spwStr,baselineStr,
		 scanStr,arrayStr,uvdistStr,taqlStr,integ,
		 chanStep,combineStr,corrStr,intentStr,obsStr);
      
      // //MS ms(MSNBuf,Table::Update),selectedMS(ms);
      // MeasurementSet ms(MSNBuf,TableLock(TableLock::AutoNoReadLocking)),selectedMS(ms);

      // if (OutMSBuf != "")
      // 	{
      // 	  //
      // 	  // Damn CASA::Strings!
      // 	  //
      // 	  String OutMSName(OutMSBuf), WhichCol(WhichColStr);
      // 	  //	    SubMS splitter(selectedMS);
      // 	  //
      // 	  // SubMS class is not msselection compliant (it's a strange
      // 	  // mix of msselection and selection-by-hand)!
      // 	  //
      // 	  SubMS splitter(ms);
      // 	  Vector<int> nchan(1,10), start(1,0), step(1,1);
      // 	  String CspwStr(spwStr), CfieldStr(fieldStr), CbaselineStr(baselineStr),
      // 	    CscanStr(scanStr), CuvdistStr(uvdistStr), CtaqlStr(taqlStr), CtimeStr(timeStr);
      // 	  splitter.setmsselect(CspwStr, CfieldStr, CbaselineStr, CscanStr, CuvdistStr,
      // 			       CtaqlStr);//, nchan,start, step);

      // 	  splitter.selectTime(integ,CtimeStr);
      // 	  splitter.makeSubMS(OutMSName, WhichCol);
      // 	}
      //      cerr << "Number of selected rows: " << selectedMS.nrow() << endl;
    }
  catch (clError& x)
    {
      x << x.what() << std::endl;
      restartUI=true;
    }
  catch (MSSelectionError& x)
    {
      std::cerr << "###MSSelectionError: " << x.getMesg() << std::endl;
      restartUI=true;
    }
  //
  // Catch any exception thrown by AIPS++ libs.  Do your cleanup here
  // before returning to the UI (if you choose to).  Without this, all
  // exceptions (AIPS++ or otherwise) are caught in the default
  // exception handler (which is installed by the CLLIB as the
  // clDefaultErrorHandler).
  //
  catch (AipsError& x)
    {
      std::cerr << "###AipsError: " << x.getMesg() << std::endl;
      restartUI=true;
    }
  if (restartUI) RestartUI(RENTER);
}
#endif // SUBMS_LIBRARY_BUILD
