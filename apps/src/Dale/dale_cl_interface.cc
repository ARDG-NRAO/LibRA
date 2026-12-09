/**
 * @file
 * This file contains the implementation of the main function and UI function for the TableInfo application.
 * The TableInfo application is a command-line tool that provides information about a MeasurementSet table.
 * It takes input table name and output file name as command-line arguments.
 * It uses the TableInfo_func function to extract information from the input table and write it to the output file.
 */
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
#include <dale.h>


#define RestartUI(Label)  {if(clIsInteractive()) {goto Label;}}
//#define RestartUI(Label)  {if(clIsInteractive()) {clRetry();goto Label;}}
//


void UI(bool restart, int argc, char **argv, bool interactive,
	std::string& imageName, 
	std::string& weightImageName, 
	std::string& sowImageName, 
        std::string& normtype, std::string& imType,
        float& pblimit, 
        //float& psfcutoff,
        bool& computePB,
        std::string& taylorWtName)// bool& normalize_weight)
{
  clSetPrompt(interactive);

  if (!restart)
    {
      BeginCL(argc,argv);
      clInteractive(0);
    }
  else
   clRetry();
  try
    {
      SMap watchPoints; VString exposedKeys;
      int i;

      i=1;clgetValp("imagename", imageName,i);  
      //i=1;clgetSValp("normtype", normtype,i);

      InitMap(watchPoints,exposedKeys);
      exposedKeys.push_back("weightimage");
      exposedKeys.push_back("sowimage");
      watchPoints["residual"]=exposedKeys;
      watchPoints["model"]=exposedKeys;

      i=1;clgetValp("imtype", imType, i, watchPoints);
      i=1;clgetValp("weightimage", weightImageName, i);
      i=1;clgetValp("sowimage", sowImageName, i);
      clSetOptions("imtype",{"psf","residual","model"});

      i=1;clgetValp("pblimit", pblimit,i);
      //      i=1;clgetValp("psfcutoff", psfcutoff,i);
      i=1;clgetValp("computepb", computePB, i);
      i=1;clgetValp("taylorwt", taylorWtName, i);
      //      i=1;clgetValp("normalizeweight", normalize_weight, i);
      

      EndCL();
    }
  catch (clError x)
    {
      x << x << std::endl;
      if (x.Severity() == CL_FATAL) {throw;} // Re-throw instead of exit - allows proper exception handling
    }
  if (imageName=="")
    throw(AipsError("Input image name not set."));
}
//
//-------------------------------------------------------------------------
//
#ifndef DALE_LIBRARY_BUILD
int main(int argc, char **argv)
{
  //
  //---------------------------------------------------
  //
  std::string imageName="", normtype="flatnoise", imType="psf";
  std::string wtImageName="", sowImageName="";
  float pblimit=0.2, psfcutoff=0.35;
  bool computePB=false;
  // tt0 weight image (roadrunner's term-0 PSF peak); empty = ordinary path
  std::string taylorWtName="";
  // Setting the default to false, in prep for removing it in the next commmit
  bool normalize_weight=false;
  bool restartUI=false;
  bool interactive = true;

 RENTER:// UI re-entry point.
  try
    {
      UI(restartUI,argc, argv, interactive, 
	 imageName, wtImageName, sowImageName,
	 normtype, 
	 imType, pblimit,
	 //psfcutoff,
	 computePB, taylorWtName);
	 //normalize_weight);
      
      restartUI = False;
      //
      //---------------------------------------------------
      //
      Dale::dale(imageName, wtImageName, sowImageName,
		 normtype, imType,
		 pblimit,
		 //psfcutoff,
		 computePB, taylorWtName);
	//		 normalize_weight);
    }
  catch (clError& x)
    {
      x << x.what() << std::endl;
      restartUI=True;
    }
  //
  // Catch any exception thrown by AIPS++ libs.  Do your cleanup here
  // before returning to the UI (if you choose to).  Without this, all
  // exceptions (AIPS++ or otherwise) are caught in the default
  // exception handler clDefaultErrorHandler (installed by the CLLIB).
  //
  catch (AipsError& x)
    {
      std::cerr << "###AipsError: " << x.getMesg() << std::endl;
      restartUI=True;
      //      exit(0);
    }
  if (restartUI) RestartUI(RENTER);
}
#endif // DALE_LIBRARY_BUILD
