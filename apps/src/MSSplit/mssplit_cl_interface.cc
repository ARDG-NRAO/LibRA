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
/**
 * This file contains the implementation of the MSSplit command line interface.
 * It provides a UI function to interact with the user and parse command line arguments.
 * The UI function takes in various parameters such as input and output table names, selection criteria, etc.
 * The main function initializes these parameters and calls the UI function to start the interaction with the user.
 */


#include <parafeed.h>
#include <mssplit.h>

//
//-------------------------------------------------------------------------
//
#define RestartUI(Label)  {if(clIsInteractive()) {goto Label;}}
//#define RestartUI(Label)  {if(clIsInteractive()) {clRetry();goto Label;}}
//


void UI(Bool restart, int argc, char **argv, bool interactive, std::string& MSNBuf, std::string& OutMSBuf, bool& deepCopy,
	std::string& fieldStr, std::string& timeStr, std::string& spwStr, std::string& baselineStr,
	std::string& scanStr, std::string& arrayStr, std::string& uvdistStr,std::string& taqlStr, std::string& polnStr,
	std::string& stateObsModeStr, std::string& observationStr)
{
  clSetPrompt(interactive);

  if (!restart)
    {
      BeginCL(argc,argv);
      clInteractive(0);
    }
  //else
  // clRetry();
  //REENTER:
  try
    {
      int i;
      // can't init the follwoing; otherwise, the values passed through the non-interactive UI would be reset.
      //MSNBuf=OutMSBuf=timeStr=baselineStr=uvdistStr=scanStr=arrayStr=polnStr=stateObsModeStr="";
      i=1;clgetSValp("ms", MSNBuf,i);  
      i=1;clgetSValp("outms",OutMSBuf,i);  
      i=1;clgetBValp("deepcopy",deepCopy,i);
      clgetFullValp("field",fieldStr);
      clgetFullValp("time",timeStr);  
      clgetFullValp("spw",spwStr);  
      clgetFullValp("poln",polnStr);  
      clgetFullValp("baseline",baselineStr);  
      clgetFullValp("scan",scanStr);  
      clgetFullValp("array",arrayStr);  
      clgetFullValp("uvdist",uvdistStr);  
      clgetFullValp("stateobsmode",stateObsModeStr);  
      clgetFullValp("observation",observationStr);  
      dbgclgetFullValp("taql",taqlStr);  
      EndCL();

      // do some input parameter checking now.
      std::string mesgs;

      if (MSNBuf=="")
       mesgs += "Input MS name not set.\n";

      if (mesgs != "")
       clThrowUp(mesgs,"###Fatal", CL_FATAL);
    }
  catch (clError& x)
    {
       x << x << std::endl;
      if (x.Severity() == CL_FATAL) {throw;} // Re-throw instead of exit - allows proper exception handling
    }
}

#ifndef MSSPLIT_LIBRARY_BUILD
int main(int argc, char **argv)
{
  //
  //---------------------------------------------------
  //
  //  MSSelection msSelection;
  std::string MSNBuf,OutMSBuf,fieldStr,timeStr,spwStr,baselineStr,
    uvdistStr,taqlStr,scanStr,arrayStr, polnStr,stateObsModeStr,
    observationStr;
  Bool deepCopy=0;
  Bool restartUI=False;

 //REENTER:// UI re-entry point.
  //
  //---------------------------------------------------
  //
  // Make a new scope, outside of which there should be no tables left open.
  //
  {
    try
      {
	MSNBuf=OutMSBuf=fieldStr=timeStr=spwStr=baselineStr=
	  uvdistStr=taqlStr=scanStr=arrayStr=polnStr=
	  stateObsModeStr=observationStr=fieldStr="";
	spwStr="*";
	deepCopy=0;

        bool interactive = true;

	UI(restartUI,argc, argv, interactive, MSNBuf,OutMSBuf, deepCopy,
	   fieldStr,timeStr,spwStr,baselineStr,scanStr,arrayStr,
	   uvdistStr,taqlStr,polnStr,stateObsModeStr,observationStr);
	restartUI = False;

	MSSplit_func(MSNBuf,OutMSBuf, deepCopy,fieldStr,timeStr,
		     spwStr,baselineStr,scanStr,arrayStr,uvdistStr,
		     taqlStr,polnStr,stateObsModeStr,observationStr);
      }
    catch (clError& x)
      {
    	x << x.what() << std::endl;
    	restartUI=True;
      }
    catch (MSSelectionError& x)
      {
    	std::cerr << "###MSSelectionError: " << x.getMesg() << std::endl;
    	restartUI=True;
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
    	restartUI=True;
      }
  }

  showTableCache();
  //if (restartUI)
  //restartUI=True;
  //RestartUI(REENTER);
}
#endif // MSSPLIT_LIBRARY_BUILD
