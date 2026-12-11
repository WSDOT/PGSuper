///////////////////////////////////////////////////
// 
// RunRegression.js 
// A script for running PGSuper regression tests.
// Run with /? to get help.
//
//
///////////////////////////////////////////////////

// first some defaults
var PGSuperVersion = "Debug";
var PGSuperPlatform = "WIN32";
var DoSendEmail=false;
var EmailAddress = new String;
var ExecuteCommands=true; // if false, only show commands
var RunMultipleFiles=false;
var AppName = "PGSuper";
var FileExt = "pgs";
var RunBothApplications = false; // /AAll: this runner does PGSuper (and TOGA) and starts a second runner for PGSplice
var KeepConfiguration = false;   // /K: don't restore the library configuration at the end (the PGSplice runner started by /AAll)
var PGSpliceRunner = null;       // that second runner while it runs
var PGSpliceRunnerLog = "";      // its output


var startDate = new Date();

// timing (see "timing (Part 1, step 1.0)" below); set here because the script can quit before reaching the functions
var TimingFile = null;           // the open RegTiming CSV file
var TimingSequence = 0;          // row number
var RunningModels = new Array(); // models started and not yet recorded
var startTime = startDate.getTime();

// hack for convenience:
// set up drives so all machines work without command line options
var wsShell = new ActiveXObject("WScript.Shell");

// Retrieve ARPDIR environment variable
var projectDir = wsShell.ExpandEnvironmentStrings("%ARPDIR%");

// Check if ARPDIR is defined
if (!projectDir || projectDir === "%ARPDIR%") {
    throw new Error("Environment variable ARPDIR is not defined.");
}

// Extract the drive letter from ARPDIR
var PGSuperDrive = projectDir.split(':')[0] + ':';

var FSO = new ActiveXObject("Scripting.FileSystemObject");

// Create file name for timer file
var timerFileDate = new String;
timerFileDate = startDate.toString();
timerFileDate = timerFileDate.replace(/ /gi, "_"); // regular expression pinta to make a reasonable file name
timerFileDate = timerFileDate.replace(/:/gi, ";");
var timerFileName = new String;
timerFileName = "\\ARP\\PGSuper\\RegressionTest\\RegTimer_" + timerFileDate + ".log";

// parse the command line and set options
var st = ParseCommandLine();

if ( ExecuteCommands )
{
   var timerFile = FSO.OpenTextFile(timerFileName, 2, true); // 2 = write new file
   timerFile.WriteLine("********** Starting new regr test at: " + startDate.toString() + " elapsed times in minutes *************");
}

if (st!=0)
{
   CleanUpTest();
   WScript.Quit(st);
}

// global vars
var currSpan="All";
var currGirder="EI";

var OldCatalogServer = new String;
var NewCatalogServer = new String("Regression");
var OldCatalogPublisher = new String;
var NewCatalogPublisher = new String("Regression");

var Application = projectDir + "\\BridgeLink\\RegFreeCOM\\" +PGSuperPlatform+"\\"+PGSuperVersion+"\\BridgeLink.exe ";
var StartFolderSpec = new String( projectDir + "\\PGSuper\\RegressionTest" );
var CurrFolderSpec  = new String( projectDir + "\\PGSuper\\RegressionTest\\Current" );
var DatumFolderSpec = new String( projectDir + "\\PGSuper\\RegressionTest\\Datum" );

var ErrorsExist = false;

var concurrencyCount = 1; // keeps track of number of concurrent processes
var maxConcurrencyCount = 4; // maximum number of concurrent processes

// make sure pgsuper.exe exists
if (!FSO.FileExists(Application))
{
   DisplayMessage("Error - Program File: "+Application+" does not exist - Script Terminated");
   CleanUpTest();
   WScript.Quit(1);
}

// Timing data for every model (Part 1, step 1.0 of the COM migration plan): RegTiming_<computer>_<date>_<app>.csv
// in this folder, one row per program run, plus a header with the run context. RegTimingSummary.js summarizes it.
if (ExecuteCommands)
{
   OpenTimingFile();
}

// Ensure TxDOT Extension Agent is enabled. It is required for the /Tx commands
var OldTxDOTAgentState = wsShell.RegRead("HKEY_CURRENT_USER\\Software\\Washington State Department of Transportation\\PGSuper\\Extensions\\{3700B253-8489-457c-8A6D-D174F95C457C}");
if (OldTxDOTAgentState == "Disabled") {
    DisplayMessage("********");
    DisplayMessage("********");
    DisplayMessage("Error - TxDOTAgent extensions are not Enabled - Regression tests depend");
    DisplayMessage("        on this to output test data.");
    DisplayMessage("        To fix: Start PGSuper and enable the TxDOT extensions from");
    DisplayMessage("        the Manage Extensions dialog.");
    DisplayMessage("********");
    DisplayMessage("********");
    WScript.Quit(1);
}


// Ensure XBRate Extension Agent is enabled. It is required for the /XBR commands
var OldXBRateAgentState = wsShell.RegRead("HKEY_CURRENT_USER\\Software\\Washington State Department of Transportation\\PGSuper\\Extensions\\{60BF2930-673C-4d29-B654-8A2E0879DE2B}");
if (OldXBRateAgentState == "Disabled") {
    DisplayMessage("********");
    DisplayMessage("********");
    DisplayMessage("Error - XBRateAgent extensions are not Enabled - Regression tests depend");
    DisplayMessage("        on this to output test data.");
    DisplayMessage("        To fix: Start PGSuper and enable the XBrate extensions from");
    DisplayMessage("        the Manage Extensions dialog.");
    DisplayMessage("********");
    DisplayMessage("********");
    WScript.Quit(1);
}

// First clean up results from any old runs and set up environment
var CurrentFolder = StartFolderSpec;
InitTest(CurrentFolder);

if (RunBothApplications)
{
   StartPGSpliceRunner();
}

var CurrCommand="TestR";
// DisplayMessage("Before RunTest, Command is " + CurrCommand);
RunTest(CurrentFolder,CurrCommand);

if(ExecuteCommands)
{
    // Models started in the background (/M) may still be running: wait for them so that their .err files
    // are checked and their times recorded
    WaitForAllModels();
}

if (RunBothApplications)
{
    WaitForPGSpliceRunner(); // before checking the .err files and restoring the library configuration
}

if(ExecuteCommands)
{
    CheckResults(CurrentFolder);
}

CleanUpTest();

var st = 0;
if (ErrorsExist)
{
   st = 1;
}
else if (ExecuteCommands)
{
   // only report success if the tests were actually run... /N output is captured to create bat files
   DisplayMessage("Test Successful - no errors");
}

var endDate = new Date();
var endTime = endDate.getTime();
var elapsed = (endTime-startTime)/60000.0;
DisplayMessage("Elapsed Time was: "+elapsed+" Minutes");

if ( ExecuteCommands )
{
   // only log times if the tess were actually run... (don't log times when /N option is used... it isn't meaninful data)
   var myFile = FSO.OpenTextFile("\\ARP\\PGSuper\\RegressionTest\\RegTest.log",8,true); // 8 = ForAppending (for some reason the ForAppending constant isn't defined)
   myFile.WriteLine(endDate.toString() + " : Elapsed Time was: "+elapsed+" Minutes");
   myFile.close();

   timerFile.WriteLine(endDate.toString() + " : Total Elapsed Time was: " + elapsed + " Minutes");
   timerFile.close();  

   CloseTimingFile(endDate, elapsed);
}
      
WScript.Quit(st);

// --------------------- functions ------------------
function RunTest (currFolder, currCommand) 
{
   // find all .pgs files and run pgsuper on them
   var Folder = FSO.GetFolder(currFolder);
   var ff = new Enumerator(Folder.SubFolders);
   for (; !ff.atEnd(); ff.moveNext())
   {
      var folderName = new String(ff.item());

      // Don't walk into forbidden 
      if (IsForbiddenFolder(folderName))
      {
         continue;
      }

      var subFolder = FSO.GetFolder(ff.item());

      // Need to parse current command here if in folder name
      var newCommand = ParseCommandFromFolderName(currCommand, subFolder.Name);
      
      if (newCommand!="TxToga")
      {
         // Not TOGA - get pgsuper files
         var fc = new Enumerator(subFolder.Files);

         // Get number of pgs files
         var nPgsFiles = 0;
          for (; !fc.atEnd(); fc.moveNext() )
          {
             s = new String(fc.item());
            
            idx = s.indexOf(FileExt);
            if (-1 != idx)
               nPgsFiles++;
          }
          
          var fileCount = 0;
          for (fc.moveFirst(); !fc.atEnd(); fc.moveNext())
          {
             s = new String(fc.item());
            
            idx = s.indexOf(FileExt);
            if (-1 != idx) {
               fileCount++; // processing a pgs file.. increment count
               
               // Get span and girder from file name
               var newSG = new SpanGirder();
               newSG = ParseGirderFromFileName(s, currSpan, currGirder);

               var outFile= new String;
               if (newCommand == "TestR"  || newCommand == "XBRTest" )
               {
                  // Strip output file name when 1250 is used (1250's generate their own file names)
                  outFile = "";
                  cmd = Application + " /" + newCommand + " " + s; 
               }
               else
               {
                  outFile = s.substring(0,idx) + "@" + newCommand + "_" + newSG.m_Span + "_" + newSG.m_Girder + ".Test";
                  cmd = Application + " /" + newCommand + " " + s + " " + outFile + " " + newSG.m_Span + " " + newSG.m_Girder;
               }


               var bBackground = false;
               if (RunMultipleFiles && fileCount != nPgsFiles) 
               {
                  // if we are running multiple files and this is not the last PGS file, add the spawning code
                  // don't ever want to do this for the last non-TOGA file. we must wait until the last non-TOGA
                  // file is done so that we don't change the library too soon

                   if (concurrencyCount < maxConcurrencyCount || 
                       s.search("LRFrame2") != -1 ||
                       s.search("I_5_SCIP") != -1 ||
                       s.search("KEEHI_IV") != -1 ||
                       s.search("ShearKeyLoadBug") != -1
                       )
	               {
                      bBackground = true; // started without waiting for it to finish
                	  concurrencyCount++;
	               }
	               else 
	               {
        	          concurrencyCount = 1;
	               }
               }

               if(ExecuteCommands)
               {
                   DisplayMessage("Running: " + (bBackground ? "(background) " : "") + cmd);
                   DisplayMessage("");
                   var model = StartModel(cmd, "model", s, subFolder.Name, newCommand, newSG.m_Span, newSG.m_Girder, bBackground);
                   if (!bBackground)
                   {
                      WaitForModel(model);
                   }
               }
               else
               {
                   DisplayMessage((bBackground ? "(background) " : "") + cmd);
               }
            }
         }   
     }
     else
     {
         if ( AppName != "PGSPLICE" )
         {
         // testing TOGA - need to set library to txdot
         SetTOGALibrary("TxDOTRegressionTest", "TxDOTRegressionTest");
          
         var fc = new Enumerator(subFolder.Files);
         for (; !fc.atEnd(); fc.moveNext())
         {
            s = new String(fc.item());
         
            idx = s.indexOf(".toga");
            if (-1 != idx)
            {
               var outFile= new String;
               outFile = s.substring(0,idx) + "@" + newCommand + ".Test";
               cmd = Application + " /" + newCommand + " " + s + " " + outFile;

               if(ExecuteCommands)
               {
                   DisplayMessage("Running: "+ cmd);
                   DisplayMessage("");
                   WaitForModel(StartModel(cmd, "model", s, subFolder.Name, newCommand, "", "", false));
               }
               else
               {
                   DisplayMessage(cmd);
               }
            }
         }
         
         // Back to current testing library
         SetPGSuperLibrary(NewCatalogServer, NewCatalogPublisher);
         }
     }

     // Recurse
     RunTest(subFolder,newCommand);
   }
}

function InitTest(currFolder) 
{
    if (ExecuteCommands)
    {
       // clean up temporary files - only when actual test
       CleanFolder(currFolder);
    }
   
   // Save initial server and publisher
   OldCatalogServer = wsShell.RegRead("HKEY_CURRENT_USER\\Software\\Washington State Department of Transportation\\PGSuper\\Options\\CatalogServer2");
   OldCatalogPublisher = wsShell.RegRead("HKEY_CURRENT_USER\\Software\\Washington State Department of Transportation\\PGSuper\\Options\\Publisher2");
   
   // Run PGSuper to set new server and publisher
   SetPGSuperLibrary(NewCatalogServer, NewCatalogPublisher);
}   

function SetPGSuperLibrary(server, publisher)
{
   var cmd = new String;
   cmd = Application + "/App=" + AppName + " /Configuration=\"" + server + "\":\"" + publisher + "\"";

   if(ExecuteCommands)
   {
       DisplayMessage("Running: "+ cmd);
       DisplayMessage("");
       WaitForModel(StartModel(cmd, "setup", "", "", "Configuration", "", "", false));
   }
   else
   {
       DisplayMessage(cmd);
   }
}

function SetTOGALibrary(server, publisher)
{
   var cmd = new String;
   cmd = Application + "/App=TOGA" + " /Configuration=\"" + server + "\":\"" + publisher + "\"";

   if(ExecuteCommands)
   {
       DisplayMessage("Running: "+ cmd);
       DisplayMessage("");
       WaitForModel(StartModel(cmd, "setup", "", "", "Configuration", "", "", false));
   }
   else
   {
       DisplayMessage(cmd);
   }
}


function CleanFolder(currFolder)
{
   var Folder = FSO.GetFolder(currFolder);
   var ff = new Enumerator(Folder.SubFolders);
   for (; !ff.atEnd(); ff.moveNext())
   {
      var folderName = new String(ff.item());

      // Don't walk into forbidden folders
      if (IsForbiddenFolder(folderName))
      {
         continue;
      }

      var subFolder = FSO.GetFolder(ff.item());

      // Only this run's own results are deleted: the results of this application's models (.pgs or .spl,
      // and .toga for PGSuper), so PGSuper and PGSplice can run side by side without deleting each other's results.
      var models = new Object();
      var fm = new Enumerator(subFolder.Files);
      for (; !fm.atEnd(); fm.moveNext())
      {
         var modelName = new String(FSO.GetFileName(fm.item())).toLowerCase();
         var modelExt = modelName.substring(modelName.lastIndexOf("."));
         if (modelExt == FileExt.toLowerCase() || (modelExt == ".toga" && AppName != "PGSPLICE"))
         {
            models[modelName.substring(0, modelName.lastIndexOf("."))] = true;
         }
      }

      var fc = new Enumerator(subFolder.Files);
      for (; !fc.atEnd(); fc.moveNext())
      {
        s = new String(fc.item());
        s = s.toLowerCase();
        var resultName = new String(FSO.GetFileName(s));
        var resultBase = (-1 != resultName.indexOf("@")) ? resultName.substring(0, resultName.indexOf("@")) : resultName.substring(0, resultName.lastIndexOf("."));
        if (models[resultBase] !== true)
        {
           continue; // not a result of one of this run's models
        }
        if ( -1!=s.indexOf(".err") || -1!=s.indexOf(".test") || -1!=s.indexOf(".dbr") || -1!=s.indexOf(".dbp") || -1!=s.indexOf(".log") || -1!=s.indexOf(".timing") )
        {
           try
           {
              FSO.DeleteFile(s);
           }
           catch (err)
           {
              // Another run cleaning at the same time (PGSuper and PGSplice side by side) may have deleted it
              // between listing and deleting. That's fine; anything else is an error.
              if (FSO.FileExists(s))
              {
                 throw err;
              }
           }
        }

      }

      // recurse to subfolders
      CleanFolder(subFolder);
   }
}

// /AAll: PGSplice runs in a second runner at the same time as PGSuper (each cleans only its own results).
// The second runner keeps the library configuration (/K); this one restores it once both are done, so the
// shared setting is never switched back while models are still running.
function StartPGSpliceRunner()
{
   var stamp = new Date();
   PGSpliceRunnerLog = StartFolderSpec + "\\RegRun_PGSPLICE_" + stamp.getTime() + ".log";
   var cmd = "cmd.exe /D /C cscript.exe //nologo \"" + WScript.ScriptFullName + "\" /APGSplice /V" + PGSuperVersion + " /P" + PGSuperPlatform + " /K"
           + (RunMultipleFiles ? " /M" : "") + (ExecuteCommands ? "" : " /N")
           + " <NUL >\"" + PGSpliceRunnerLog + "\" 2>&1";
   DisplayMessage("Starting the PGSplice runner (its output is shown at the end): " + cmd);
   DisplayMessage("");
   PGSpliceRunner = wsShell.Exec(cmd);
}

function WaitForPGSpliceRunner()
{
   if (PGSpliceRunner == null)
   {
      return;
   }
   while (PGSpliceRunner.Status == 0)
   {
      WScript.Sleep(1000);
   }
   DisplayMessage("");
   DisplayMessage("---------- PGSplice runner (exit code " + PGSpliceRunner.ExitCode + ") ----------");
   if (FSO.FileExists(PGSpliceRunnerLog))
   {
      var log = FSO.OpenTextFile(PGSpliceRunnerLog, 1);
      if (!log.AtEndOfStream)
      {
         DisplayMessage(log.ReadAll());
      }
      log.Close();
      if (!ExecuteCommands)
      {
         FSO.DeleteFile(PGSpliceRunnerLog);
      }
      else
      {
         DisplayMessage("(also in " + PGSpliceRunnerLog + ")");
      }
   }
   DisplayMessage("---------- end of PGSplice runner ----------");
   if (PGSpliceRunner.ExitCode != 0)
   {
      ErrorsExist = true;
   }
   PGSpliceRunner = null;
}

function CleanUpTest() 
{
   if (Application === undefined)
   {
      return; // quitting before the program was found (e.g. /?): nothing was changed
   }

   if (KeepConfiguration)
   {
      return; // the runner that started this one restores it when both are done
   }

   // Restore registry to where it was before we started
   // Run PGSuper to set new server and publisher
   SetPGSuperLibrary(OldCatalogServer, OldCatalogPublisher);
}

function CheckResults(currFolder) 
{
   // first check to see if any .err files exist.
   // clean up empty error files 

   var Folder = FSO.GetFolder(currFolder);
   var ff = new Enumerator(Folder.SubFolders);
   for (; !ff.atEnd(); ff.moveNext())
   {
      var folderName = new String(ff.item());

      // Don't walk into forbidden folders
      if (IsForbiddenFolder(folderName))
      {
         continue;
      }

      var subFolder = FSO.GetFolder(ff.item());

      var fc = new Enumerator(subFolder.Files);
      for (; !fc.atEnd(); fc.moveNext())
      {
        s = new String(fc.item());
        s = s.toLowerCase();
        if ( -1!=s.indexOf(".err") )
        {
           fil = fc.item();
           if (fil.size == 0)
           {
               FSO.DeleteFile(fil);
           }
           else
           {
               ErrorsExist = true;
               DisplayMessage("Test Failed - .err files exist in: "+subFolder);
               continue;
           }
        }

      }

      CheckResults(subFolder) 
   }
  
}


function ParseCommandFromFolderName(currCommand, folderName)
{
  var idx = folderName.indexOf("-")
  if ( -1 != idx)
  {
     // We have a -, so parse command to end of name
     var s = folderName.substr(idx+1); 
     s = s.toUpperCase();

     var s3 = s.substr(0,3); // take first three characters to check for Tx commands
     var s4 = s.substr(0,4); // take first four characters to check for Tx commands
     var cmd;

     if (s4=="TXAT")
     {
        cmd = "TxAT";
     }
     else if (s4=="TXDT")
     {
        cmd = "TxDT";
     }
     else if (s4 == "TXDS") {
         cmd = "TxDS";
     }
     else if (s4 == "TXDX")
     {
        cmd = "TxDx";
     }
     else if (s=="TESTDF")
     {
        cmd = "TestDF";
     }
     else if (s3=="125")
     {
        cmd = "TestR"; // only full regression for now
     }
     else if (s=="TXTOGA")
     {
        cmd = "TxToga";
     }
     else if ( s == "XBRTEST" )
     {
        cmd = "XBRTest"
     }
     else if ( s == "TESTGEOMETRY" )
     {
        cmd = "TestGeometry"
     }
     else
     {
         DisplayMessage("Error - Invalid Folder Name, could not parse command: "+s);
         CleanUpTest();
         WScript.Quit(1);
     }

     return cmd;
     
  }
  else
  {
     // No new command, use old one
     return currCommand;
  }
}

// Use bizarre javascript syntax to create a spanGirder combination so our function below has something to return
function SpanGirder()
{
   this.m_Span = "Error";
   this.m_Girder = "Error";
}


function ParseGirderFromFileName(fileName, currSpan, currGirder)
{
  // Our defaults if nothing is parsed
  var newSpanGirder = new SpanGirder();
  newSpanGirder.m_Span = currSpan;
  newSpanGirder.m_Girder = currGirder;

  // First strip path from fileName
  var slashIdx = fileName.lastIndexOf("\\");
  if ( -1 != slashIdx)
  {
     fileName = fileName.substring(slashIdx, fileName.length);
  }

  var firstDashIdx = fileName.indexOf("-")
  if ( -1 != firstDashIdx)
  {
     var secondDashIdx = fileName.indexOf("-",firstDashIdx+1);
     var firstDotIdx = fileName.indexOf(".");
     
     // span is first
     var spanName = new String;
     if (-1 != secondDashIdx)
     {
         spanName = fileName.substring(firstDashIdx+1,secondDashIdx);
     }
     else
     {
         spanName = fileName.substring(firstDashIdx+1,firstDotIdx);
     }

     spanName = spanName.toUpperCase();
     if (spanName=="ALL")
     {
        newSpanGirder.m_Span = "ALL";
     }
     else
     {
         // span must be a number
         var spanNum = new Number(spanName);
         if (!isNaN(spanNum))
         {
            newSpanGirder.m_Span = spanNum;
         }
         else
         {
            DisplayMessage("Error - Could not parse span number from File Name: "+fileName);
            CleanUpTest();
            WScript.Quit(1);
         }
     }

     // Go after girder name next
     if (-1 != secondDashIdx)
     {
         var girderName = new String;
         girderName = fileName.substring(secondDashIdx+1,firstDotIdx);
         girderName = girderName.toUpperCase();

         if (girderName=="ALL")
         {
            newSpanGirder.m_Girder = "ALL"
         }
         else if (girderName=="EI")
         {
            newSpanGirder.m_Girder = "EI";
         }
         else
         {
            // valid girder names at this time are A-Z
            if (girderName.length==1 && girderName>="A" && girderName<="Z")
            {
               newSpanGirder.m_Girder = girderName;
            }
            else
            {
               DisplayMessage("Error - Could not parse girder number from File Name: "+fileName);
               CleanUpTest();
               WScript.Quit(1);
            }
         }
     }
  }

  return newSpanGirder;
}

function ParseCommandLine()
{
   var didDrive=0; // drive on command line?
   var didVersion=0; // Release or Debug on command line?
   var didPlatform=0;
   var objArgs = WScript.Arguments;
   var I;
   for (I=0; I<objArgs.Count(); I++)
   {
      var s = new String(objArgs(I));
        
      if (s.charAt(0)=="/" || s.charAt(0)=="-")
      {
       if (s.charAt(1)=="?")
       {
         DisplayMessage("--- Help for Test.js - Regression Testing Script ---");
         DisplayMessage("Command Line options:");
         DisplayMessage("    /?             - Help (you are here)");
         DisplayMessage("    /D<drive-name> - Drive where PGSuper is installed (e.g., /DC:)");
         DisplayMessage("    /V<version>    - Version of PGSuper to test (either \"Debug\", \"Profile\", or \"Release\"");
         DisplayMessage("    /P<platform>   - Platform (Win32 or X64)");
         DisplayMessage("    /N             - No execute. Display but do not execute pgsuper commands.");
         DisplayMessage("    /M             - Run multiple files.");
         DisplayMessage("    /A<app>        - PGSuper (with TOGA), PGSplice, or All (both at once: PGSuper here and a second");
         DisplayMessage("                     runner for PGSplice, whose output is shown at the end). RunRegression.BAT uses All.");
         DisplayMessage("    /K             - Keep the library configuration at the end (used by the PGSplice runner of /AAll)");
         DisplayMessage("");
         DisplayMessage("Timing: every run writes RegTiming_<computer>_<date>_<app>.csv in the RegressionTest folder");
         DisplayMessage("(one row per program run) and TestAgent writes a .timing file next to each model's results.");
         DisplayMessage("Summarize them with: cscript RegTimingSummary.js /? ");
         DisplayMessage("");
         return 1;
       }
       else if (s.charAt(1)=="A" || s.charAt(1)=="a")
       {
          var app = s.substring(2,s.length);
          app = app.toUpperCase();
          if ( app=="ALL" )
          {
              AppName = "PGSUPER";
              FileExt = ".pgs";
              RunBothApplications = true;
          }
          else if ( app=="PGSUPER" || app=="PGSPLICE" )
          {
              AppName = app;
              if ( app=="PGSUPER" )
                 FileExt = ".pgs";
              else
                 FileExt = ".spl";
          }
          else
          {
             DisplayMessage("Invalid application - must be PGSuper, PGSplice or All");
             DisplayMessage("String was: \""+app+"\"");
             return 1;
          }
       }
       else if (s.charAt(1)=="D" || s.charAt(1)=="d")
       {
          var dr = s.substring(2,s.length);
          dr = dr.toUpperCase();
          if (dr.length==1 && dr.charAt(1)!=":")
          {
             DisplayMessage("Invalid format for Drive Letter - must be in form C:");
             DisplayMessage("String was: \""+dr+"\"");
             return 1;
          }
          PGSuperDrive = dr;
          didDrive=1;          
       }
       else if (s.charAt(1)=="V" || s.charAt(1)=="v")
       {
          var ver = s.substring(2,s.length);
          ver = ver.toUpperCase();
          if (ver=="DEBUG" || ver=="RELEASE"|| ver=="PROFILE")
          {
             PGSuperVersion = ver;
             didVersion=1;
          }
          else
          {
             DisplayMessage("Invalid PGSuper version on command line - must be either Release, Profile, or Debug");
             DisplayMessage("String was: \""+ver+"\"");
             return 1;
          }
       }
       else if (s.charAt(1)=="P" || s.charAt(1)=="p")
       {
          var platform = s.substring(2,s.length);
          platform = platform.toUpperCase();
          if (platform =="WIN32" || platform =="X64")
          {
             PGSuperPlatform = platform;
             didPlatform=1;
          }
          else
          {
             DisplayMessage("Invalid platform on command line - must be either Win32 or x64");
             DisplayMessage("String was: \""+platform+"\"");
             return 1;
          }
       }
       else if (s.charAt(1)=="S" || s.charAt(1)=="s")
       {
          // set up for sending email
          EmailAddress = s.substring(2,s.length);
          DoSendEmail = true;
       }
       else if (s.charAt(1)=="N" || s.charAt(1)=="n")
       {
          // No execute. Display but do not execute commands.
          ExecuteCommands=false;
       }
       else if (s.charAt(1)=="K" || s.charAt(1)=="k")
       {
          // Keep the library configuration at the end (used for the PGSplice runner that /AAll starts)
          KeepConfiguration=true;
       }
       else if (s.charAt(1)=="M" || s.charAt(1)=="m")
       {
          // Run multiple files... though this messes up timing.
          RunMultipleFiles=true;
       }
       else
       {
         DisplayMessage("Error - Bad Command line parameter"+s);
         return 1;
       }
     }
     else
     {
        DisplayMessage("Error - Bad Command line parameter: \""+s+"\"");
        return 1;
     }
   }
   
   return 0;
}

function SendEmail(status)
{
// latch onto Outlook - error will be catastrophic
var ol = new ActiveXObject("Outlook.Application");

// Return a reference to the MAPI layer
var ns = ol.GetNamespace("MAPI");

// Create a new mail message item
var newMail = ol.CreateItem(0); // olMailItem from typelib - dangerous, but only way we can play in jscript

// Add the subject of the mail message
if (st==0)
   newMail.Subject = "PGSuper Regression Test - Passed";
else
   newMail.Subject = "PGSuper Regression Test - Failed";

// Create some body text
newMail.Body = "See attached diff file for more information";

// Add  recipient and test to make sure that the address is valid using the Resolve method
var rec = newMail.Recipients.Add(EmailAddress);
rec.Type = 1; // olTo
if (! rec.Resolve )
{
    DisplayMessage( "Unable to resolve address.");
}

// Attach diff file to message
var attch = newMail.Attachments.Add(DiffFile, 1); //olByValue 
attch.DisplayName = "Diff File";

//Send the mail message
newMail.Send();
}

function IsForbiddenFolder(folderName)
{
   // Don't walk into cvs or special folders
   folderName = folderName.toUpperCase();
   var matchcvs = folderName.match("CVS");
   var matchdtm = folderName.match("DATUM");
   var match125 = folderName.match("1250_Diff");
   if (null!=matchcvs || null!=matchdtm || null!=match125)
   {
      return true;
   }

   return false;
}

// --------------------- timing (Part 1, step 1.0) ------------------
// Every program run is started with WScript.Shell.Exec, which returns a process object whose Status shows when it
// has finished. Models started in the background under /M are polled while the script waits for others, so every
// model gets its real start, end, elapsed time and exit code.

function TwoDigits(n) { return (n < 10 ? "0" : "") + n; }

function TimeStamp(d)
{
   // yyyy-mm-dd hh:mm:ss.sss (local time)
   var ms = d.getMilliseconds();
   return d.getFullYear() + "-" + TwoDigits(d.getMonth() + 1) + "-" + TwoDigits(d.getDate()) + " " +
          TwoDigits(d.getHours()) + ":" + TwoDigits(d.getMinutes()) + ":" + TwoDigits(d.getSeconds()) + "." +
          (ms < 100 ? (ms < 10 ? "00" : "0") : "") + ms;
}

function CsvField(text)
{
   var t = new String(text);
   if (t.indexOf(",") != -1 || t.indexOf("\"") != -1)
   {
      t = "\"" + t.replace(/"/g, "\"\"") + "\"";
   }
   return t;
}

function RunAndRead(cmd)
{
   // Runs a console command and returns its first line of output, or "" if it fails
   try
   {
      var e = wsShell.Exec(cmd);
      var out = e.StdOut.ReadAll();
      while (e.Status == 0)
      {
         WScript.Sleep(20);
      }
      if (e.ExitCode != 0)
      {
         return "";
      }
      var lines = out.split(/\r?\n/);
      return lines[0];
   }
   catch (err)
   {
      return "";
   }
}

function GitCommit(repoDir)
{
   // short commit hash, with "+modified" if tracked files have uncommitted changes; "unknown" without git
   var hash = RunAndRead("git -C \"" + repoDir + "\" rev-parse --short HEAD");
   if (hash == "")
   {
      return "unknown";
   }
   var changes = RunAndRead("git -C \"" + repoDir + "\" status --porcelain --untracked-files=no");
   return hash + (changes == "" ? "" : "+modified");
}

function GitBranch(repoDir)
{
   var branch = RunAndRead("git -C \"" + repoDir + "\" rev-parse --abbrev-ref HEAD");
   return branch == "" ? "unknown" : branch;
}

function OpenTimingFile()
{
   var computer = wsShell.ExpandEnvironmentStrings("%COMPUTERNAME%");
   var stamp = startDate.getFullYear() + TwoDigits(startDate.getMonth() + 1) + TwoDigits(startDate.getDate()) + "_" +
               TwoDigits(startDate.getHours()) + TwoDigits(startDate.getMinutes()) + TwoDigits(startDate.getSeconds());
   var name = StartFolderSpec + "\\RegTiming_" + computer + "_" + stamp + "_" + AppName + ".csv";

   // processor and memory, from WMI (left blank if WMI isn't available)
   var cpuName = "", memoryGB = "";
   try
   {
      var wmi = GetObject("winmgmts:\\\\.\\root\\cimv2");
      var cpus = new Enumerator(wmi.ExecQuery("SELECT Name FROM Win32_Processor"));
      if (!cpus.atEnd()) { cpuName = new String(cpus.item().Name).replace(/^\s+|\s+$/g, ""); }
      var systems = new Enumerator(wmi.ExecQuery("SELECT TotalPhysicalMemory FROM Win32_ComputerSystem"));
      if (!systems.atEnd()) { memoryGB = (Number(systems.item().TotalPhysicalMemory) / (1024 * 1024 * 1024)).toFixed(1); }
   }
   catch (err)
   {
   }

   var programDate = "";
   try
   {
      programDate = TimeStamp(new Date(FSO.GetFile(Application.replace(/\s+$/, "")).DateLastModified));
   }
   catch (err)
   {
   }

   TimingFile = FSO.OpenTextFile(name, 2, true); // 2 = write new file
   TimingFile.WriteLine("# PGSuper regression timing, format 1");
   TimingFile.WriteLine("# run_start=" + TimeStamp(startDate));
   TimingFile.WriteLine("# computer=" + computer);
   TimingFile.WriteLine("# processor=" + cpuName);
   TimingFile.WriteLine("# logical_processors=" + wsShell.ExpandEnvironmentStrings("%NUMBER_OF_PROCESSORS%"));
   TimingFile.WriteLine("# memory_gb=" + memoryGB);
   TimingFile.WriteLine("# application=" + AppName);
   TimingFile.WriteLine("# configuration=" + PGSuperVersion);
   TimingFile.WriteLine("# platform=" + PGSuperPlatform);
   TimingFile.WriteLine("# multiple_files=" + (RunMultipleFiles ? "yes" : "no"));
   TimingFile.WriteLine("# max_concurrency=" + (RunMultipleFiles ? maxConcurrencyCount : 1));
   TimingFile.WriteLine("# program=" + Application.replace(/\s+$/, ""));
   TimingFile.WriteLine("# program_date=" + programDate);
   TimingFile.WriteLine("# wbfl_commit=" + GitCommit(projectDir + "\\WBFL") + " (" + GitBranch(projectDir + "\\WBFL") + ")");
   TimingFile.WriteLine("# pgsuper_commit=" + GitCommit(projectDir + "\\PGSuper") + " (" + GitBranch(projectDir + "\\PGSuper") + ")");
   TimingFile.WriteLine("# bridgelink_commit=" + GitCommit(projectDir + "\\BridgeLink") + " (" + GitBranch(projectDir + "\\BridgeLink") + ")");
   TimingFile.WriteLine("seq,kind,folder,file,command,span,girder,background,running_at_start,start,end,elapsed_s,exit_code");
}

function CloseTimingFile(endDate, elapsedMinutes)
{
   if (TimingFile == null)
   {
      return;
   }
   TimingFile.WriteLine("# run_end=" + TimeStamp(endDate));
   TimingFile.WriteLine("# run_elapsed_min=" + elapsedMinutes.toFixed(2));
   TimingFile.close();
   TimingFile = null;
}

function StartModel(cmd, kind, file, folder, command, span, girder, bBackground)
{
   // Starts a program run without waiting; returns the record to wait on
   PollModels(); // record anything that has finished, so running_at_start is right
   var model = new Object();
   model.kind = kind;
   model.file = file;
   model.folder = folder;
   model.command = command;
   model.span = span;
   model.girder = girder;
   model.background = bBackground;
   model.runningAtStart = RunningModels.length + 1;
   model.start = new Date();
   model.exec = null;
   model.recorded = false;
   try
   {
      // Through cmd.exe with the output discarded: Exec connects the program's output to pipes, and a program that
      // wrote more than the pipe holds would block. cmd /C waits for the program and returns its exit code.
      model.exec = wsShell.Exec("cmd.exe /D /C " + cmd + " <NUL >NUL 2>&1");
   }
   catch (err)
   {
      DisplayMessage("Error - could not start: " + cmd + " (" + err.message + ")");
   }
   RunningModels.push(model);
   return model;
}

function IsFinished(model)
{
   return model.exec == null || model.exec.Status != 0; // 0 = still running
}

function RecordModel(model, endDate)
{
   if (model.recorded)
   {
      return;
   }
   model.recorded = true;
   var elapsedSeconds = (endDate.getTime() - model.start.getTime()) / 1000.0;
   var exitCode = (model.exec == null ? "not started" : model.exec.ExitCode);

   TimingSequence++;
   if (TimingFile != null)
   {
      TimingFile.WriteLine(TimingSequence + "," + CsvField(model.kind) + "," + CsvField(model.folder) + "," + CsvField(model.file) + "," +
                           CsvField(model.command) + "," + CsvField(model.span) + "," + CsvField(model.girder) + "," +
                           (model.background ? 1 : 0) + "," + model.runningAtStart + "," +
                           TimeStamp(model.start) + "," + TimeStamp(endDate) + "," + elapsedSeconds.toFixed(1) + "," + exitCode);
   }

   if (model.kind == "model")
   {
      timerFile.WriteLine(model.file + ", " + (elapsedSeconds / 60.0)); // the older RegTimer log, now with real times for every file
   }
}

function PollModels()
{
   // Records every model that has finished since the last poll
   var now = new Date();
   for (var i = RunningModels.length - 1; 0 <= i; i--)
   {
      if (IsFinished(RunningModels[i]))
      {
         RecordModel(RunningModels[i], now);
         RunningModels.splice(i, 1);
      }
   }
}

function WaitForModel(model)
{
   // Waits for one model, recording any others that finish meanwhile
   while (!IsFinished(model))
   {
      WScript.Sleep(100);
      PollModels();
   }
   PollModels();
}

function WaitForAllModels()
{
   while (RunningModels.length != 0)
   {
      WScript.Sleep(100);
      PollModels();
   }
}

function DisplayMessage(msg)
{
   // could make this modal and add dialog-type messages for interactive mode
   WScript.Echo(msg);
}

