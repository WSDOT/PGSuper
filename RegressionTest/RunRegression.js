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
var FileExt = ".pgs";
var RunBothApplications = false; // /AAll: PGSuper (with TOGA) and PGSplice models share one pool
var KeepConfiguration = false;   // /K: don't restore the library configuration at the end
var RunLabel = "PGSUPER";        // names the run in the RegTiming file: PGSUPER, PGSPLICE or ALL

// The job pool (/M): every PGSuper and PGSplice model goes into one list, and the runner keeps PoolSize programs
// running, slowest first (from the times recorded by earlier runs), without starting a model whose recorded peak
// memory would take the models running past MemoryBudgetMB. TOGA models run afterwards, because they change the
// library configuration that all three applications share.
var PoolSize = 1;                // programs running at once: 1 without /M; /M = physical cores, at most DefaultMaxPoolSize; /M:n = n
var DefaultMaxPoolSize = 12;     // the most /M runs at once: 24 at once on a 24-core i9-13900 took longer than 4 (2026-12-15)
var PoolSizeRequested = 0;       // n from /M:n (0 = not given)
var MemoryBudgetMB = 0;          // /L:n = n; otherwise the memory available when the run starts less ReserveMB (0 = unknown: no limit)
var ReserveMB = 6000;            // memory left free for the computer. 85% of what was free left 2.7 GB with the two largest
                                 // models running, and the run was stopped for low memory (2026-12-26, 31.7 GB computer)
var MemoryLimitRequestedMB = 0;  // n from /L:n (0 = not given)
var DefaultPeakMB = 600;         // assumed for a model with no recorded peak (about the 95th percentile on 2026-12-11)
var CpuName = "";                // from WMI, for the RegTiming header
var PhysicalCores = 0;
var MemoryGB = "";
var AvailableMB = 0;


// Continuing an interrupted run (/C): the models that finished in it are skipped and their results are kept
var ContinueRun = false;
var ContinuedFrom = "";          // name of the RegTiming file of the interrupted run
var FinishedModels = new Object(); // ModelBase of every model that finished in the interrupted run
var SavedCatalogServer = "";     // library setting the interrupted run would have restored at its end
var SavedCatalogPublisher = "";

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

// the applications whose models this run tests (TOGA runs with PGSuper)
var RunApps = new Array();
if (RunBothApplications)
{
   RunApps.push({ name: "PGSUPER", ext: ".pgs" });
   RunApps.push({ name: "PGSPLICE", ext: ".spl" });
}
else
{
   RunApps.push({ name: AppName, ext: FileExt });
}
var RunsPGSuper = (RunApps[0].name == "PGSUPER");

// make sure pgsuper.exe exists
if (!FSO.FileExists(Application))
{
   DisplayMessage("Error - Program File: "+Application+" does not exist - Script Terminated");
   WScript.Quit(1);
}

// The models to run, and what earlier runs recorded about them. Read before InitTest cleans the folders,
// because the .timing files of the last run are one of the sources.
GetMachineInfo();
SetPoolSize();
var Jobs = new Array();      // PGSuper and PGSplice models
var TogaJobs = new Array();  // TOGA models, run after all the others
CollectJobs(StartFolderSpec, "TestR");
if (ContinueRun)
{
   if (!LoadInterruptedRun())
   {
      WScript.Quit(1); // nothing was changed yet
   }
   var nModels = Jobs.length + TogaJobs.length;
   Jobs = RemoveFinished(Jobs);
   TogaJobs = RemoveFinished(TogaJobs);
   DisplayMessage("Continuing " + ContinuedFrom + ": " + (nModels - Jobs.length - TogaJobs.length) + " of " + nModels + " models are finished");
}
LoadHistory(Jobs);

// Timing data for every model (Part 1, step 1.0 of the COM migration plan): RegTiming_<computer>_<date>_<run>.csv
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

RunPool(Jobs);

// TOGA changes the library configuration shared by PGSuper, PGSplice and TOGA, so it runs only after every
// other model has finished (RunPool returns when they have)
RunToga(TogaJobs);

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
function CollectJobs(currFolder, currCommand)
{
   // Finds every model to run, in the order the folders are walked: PGSuper and PGSplice models into Jobs,
   // TOGA models into TogaJobs. The command comes from the folder name, the span and girder from the file name.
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

      // Need to parse current command here if in folder name
      var newCommand = ParseCommandFromFolderName(currCommand, subFolder.Name);

      var fc = new Enumerator(subFolder.Files);
      for (; !fc.atEnd(); fc.moveNext())
      {
         var s = new String(fc.item());

         if (newCommand != "TxToga")
         {
            for (var a = 0; a < RunApps.length; a++)
            {
               var idx = s.indexOf(RunApps[a].ext);
               if (-1 != idx)
               {
                  // Get span and girder from file name
                  var newSG = ParseGirderFromFileName(s, currSpan, currGirder);

                  var cmd;
                  var timingFile;
                  if (newCommand == "TestR" || newCommand == "XBRTest")
                  {
                     // TestR results are named by the program
                     cmd = Application + " /" + newCommand + " " + s;
                     timingFile = s.substring(0, s.lastIndexOf(".")) + ".timing";
                  }
                  else
                  {
                     var outBase = s.substring(0,idx) + "@" + newCommand + "_" + newSG.m_Span + "_" + newSG.m_Girder;
                     cmd = Application + " /" + newCommand + " " + s + " " + outBase + ".Test" + " " + newSG.m_Span + " " + newSG.m_Girder;
                     timingFile = outBase + ".timing";
                  }
                  Jobs.push(NewJob(cmd, RunApps[a].name, s, subFolder.Name, newCommand, newSG.m_Span, newSG.m_Girder, timingFile));
                  break;
               }
            }
         }
         else if (RunsPGSuper)
         {
            var idx = s.indexOf(".toga");
            if (-1 != idx)
            {
               var cmd = Application + " /" + newCommand + " " + s + " " + s.substring(0,idx) + "@" + newCommand + ".Test";
               TogaJobs.push(NewJob(cmd, "TOGA", s, subFolder.Name, newCommand, "", "", ""));
            }
         }
      }

      // Recurse
      CollectJobs(subFolder, newCommand);
   }
}

function NewJob(cmd, app, file, folder, command, span, girder, timingFile)
{
   var job = new Object();
   job.cmd = cmd;
   job.app = app;
   job.file = file;
   job.folder = folder;
   job.command = command;
   job.span = span;
   job.girder = girder;
   job.timingFile = timingFile;
   job.order = Jobs.length + TogaJobs.length; // the folder-walk order, for ties and for runs without /M
   job.estSeconds = -1;                       // from earlier runs; -1 = never timed
   job.estMB = -1;                            // peak memory from earlier runs; -1 = never measured
   return job;
}

function JobKey(command, file, span, girder)
{
   // the model's path below RegressionTest, so the times of a run in another workspace folder still match
   var f = new String(file).toLowerCase();
   var i = f.indexOf("\\regressiontest\\");
   return command.toLowerCase() + "|" + (i == -1 ? f : f.substring(i)) + "|" + span + "|" + girder;
}

function JobMB(job)
{
   return job.estMB < 0 ? DefaultPeakMB : job.estMB;
}

function IsOversize(job)
{
   // too big to share the memory budget with any other model. With /L the limit holds for these models, too: they
   // run alone, after the smaller ones that fit.
   return MemoryLimitRequestedMB == 0 && 0 < MemoryBudgetMB && MemoryBudgetMB < JobMB(job);
}

function ModelBase(file)
{
   // the model's path without extension, in lower case; its results start with it
   var f = new String(file).toLowerCase();
   return f.substring(0, f.lastIndexOf("."));
}

function RemoveFinished(jobs)
{
   var remaining = new Array();
   for (var i = 0; i < jobs.length; i++)
   {
      if (FinishedModels[ModelBase(jobs[i].file)] !== true) { remaining.push(jobs[i]); }
   }
   return remaining;
}

function ReadRun(path)
{
   // the header values and the finished models (exit code 0) of a RegTiming file
   var run = { header: new Object(), models: new Array() };
   var file = FSO.OpenTextFile(path, 1);
   var columns = null;
   while (!file.AtEndOfStream)
   {
      var line = file.ReadLine();
      if (line.charAt(0) == "#")
      {
         var m = /^#\s*(\w+)=(.*)$/.exec(line);
         if (m != null) { run.header[m[1]] = m[2]; }
         continue;
      }
      var fields = SplitCsvLine(line);
      if (columns == null)
      {
         columns = new Object();
         for (var k = 0; k < fields.length; k++) { columns[fields[k]] = k; }
      }
      // a line that was cut off when the run stopped doesn't have all of the fields
      else if (columns["peak_mb"] < fields.length && fields[columns["kind"]] == "model" && fields[columns["exit_code"]] == "0")
      {
         run.models.push(fields[columns["file"]]);
      }
   }
   file.Close();
   return run;
}

function LoadInterruptedRun()
{
   // Finds the newest run of the same applications and collects the models that finished in it, and in the runs it
   // continued. Returns false if it can't be continued: it ended normally, was made with another configuration, or
   // the programs are newer than the run, which would mix the results of two programs.
   var newest = null;
   var pattern = new RegExp("^RegTiming_.*_(\\d{8}_\\d{6})_" + RunLabel + "\\.csv$", "i");
   var files = new Enumerator(FSO.GetFolder(StartFolderSpec).Files);
   for (; !files.atEnd(); files.moveNext())
   {
      var m = pattern.exec(files.item().Name);
      if (m != null && (newest == null || newest.stamp < m[1])) { newest = { name: new String(files.item().Name), stamp: m[1] }; }
   }
   if (newest == null)
   {
      DisplayMessage("Error - /C: there is no earlier run to continue");
      return false;
   }

   ContinuedFrom = newest.name;
   var name = newest.name;
   var stamp = newest.stamp;
   for (var first = true; name != ""; first = false)
   {
      if (!FSO.FileExists(StartFolderSpec + "\\" + name))
      {
         DisplayMessage("Error - /C: " + name + " is missing");
         return false;
      }
      var run = ReadRun(StartFolderSpec + "\\" + name);
      if (first && run.header["run_end"] !== undefined)
      {
         DisplayMessage("Error - /C: the last run is complete, there is nothing to continue: " + name);
         return false;
      }
      if (run.header["configuration"] != PGSuperVersion || run.header["platform"] != PGSuperPlatform)
      {
         DisplayMessage("Error - /C: the last run used another configuration (" + run.header["configuration"] + " " + run.header["platform"] + "): " + name);
         return false;
      }
      for (var i = 0; i < run.models.length; i++) { FinishedModels[ModelBase(run.models[i])] = true; }
      if (run.header["library_server"] !== undefined)
      {
         SavedCatalogServer = run.header["library_server"]; // the oldest run has the setting from before any of them
         SavedCatalogPublisher = run.header["library_publisher"];
      }
      stamp = pattern.exec(name)[1];
      name = (run.header["continues"] === undefined ? "" : run.header["continues"]);
   }

   var started = new Date(Number(stamp.substring(0, 4)), Number(stamp.substring(4, 6)) - 1, Number(stamp.substring(6, 8)),
                          Number(stamp.substring(9, 11)), Number(stamp.substring(11, 13)), Number(stamp.substring(13, 15)));
   var programs = new Enumerator(FSO.GetFile(Application.replace(/\s+$/, "")).ParentFolder.Files);
   for (; !programs.atEnd(); programs.moveNext())
   {
      var program = programs.item();
      if (/\.(exe|dll)$/i.test(program.Name) && started.getTime() < new Date(program.DateLastModified).getTime())
      {
         DisplayMessage("Error - /C: " + program.Name + " is newer than the interrupted run. Start a new run without /C.");
         return false;
      }
   }
   return true;
}

function LoadHistory(jobs)
{
   // Sets each job's estimated time and peak memory from what earlier runs recorded: the .timing files the last
   // run left next to its results (peak memory), then the RegTiming files, oldest first so the newest value wins
   // (time, and peak memory once a RegTiming file records it).
   var byKey = new Object();
   for (var i = 0; i < jobs.length; i++)
   {
      byKey[JobKey(jobs[i].command, jobs[i].file, jobs[i].span, jobs[i].girder)] = jobs[i];

      if (jobs[i].timingFile != "" && FSO.FileExists(jobs[i].timingFile))
      {
         jobs[i].estMB = ReadPeakMB(jobs[i].timingFile);
      }
   }

   var csvFiles = new Array();
   var files = new Enumerator(FSO.GetFolder(StartFolderSpec).Files);
   for (; !files.atEnd(); files.moveNext())
   {
      var f = files.item();
      if (/^RegTiming_.*\.csv$/i.test(f.Name))
      {
         csvFiles.push({ path: f.Path, date: new Date(f.DateLastModified).getTime() });
      }
   }
   csvFiles.sort(function (a, b) { return a.date - b.date; });

   var nTimed = 0;
   for (var c = 0; c < csvFiles.length; c++)
   {
      var file = FSO.OpenTextFile(csvFiles[c].path, 1);
      var columns = null;
      while (!file.AtEndOfStream)
      {
         var line = file.ReadLine();
         if (line.length == 0 || line.charAt(0) == "#")
         {
            continue;
         }
         var fields = SplitCsvLine(line);
         if (columns == null)
         {
            columns = new Object();
            for (var k = 0; k < fields.length; k++) { columns[fields[k]] = k; }
            continue;
         }
         if (fields[columns["kind"]] != "model")
         {
            continue;
         }
         var job = byKey[JobKey(fields[columns["command"]], fields[columns["file"]], fields[columns["span"]], fields[columns["girder"]])];
         if (job === undefined)
         {
            continue;
         }
         var exitCode = fields[columns["exit_code"]];
         var seconds = Number(fields[columns["elapsed_s"]]);
         if (exitCode == "0" && !isNaN(seconds))
         {
            if (job.estSeconds < 0) { nTimed++; }
            job.estSeconds = seconds;
         }
         if (columns["peak_mb"] !== undefined)
         {
            var mb = Number(fields[columns["peak_mb"]]);
            if (fields[columns["peak_mb"]] != "" && !isNaN(mb) && 0 < mb)
            {
               job.estMB = mb;
            }
         }
      }
      file.Close();
   }

   var nMeasured = 0;
   for (var i = 0; i < jobs.length; i++) { if (0 <= jobs[i].estMB) { nMeasured++; } }
   DisplayMessage("Models: " + jobs.length + " (" + nTimed + " with a time and " + nMeasured + " with a peak memory from earlier runs), TOGA models: " + TogaJobs.length);
}

function ReadPeakMB(timingFile)
{
   // the peak working set TestAgent recorded (the physical memory the model used; its peak page file use is
   // committed memory, often twice as much, and isn't what runs the computer out of RAM); -1 if not recorded
   var peak = -1;
   try
   {
      var file = FSO.OpenTextFile(timingFile, 1);
      while (!file.AtEndOfStream)
      {
         var line = file.ReadLine();
         if (line.charAt(0) != "#")
         {
            break; // the header comes first
         }
         var m = /^#\s*peak_working_set_mb\s*=\s*([0-9.]+)/.exec(line);
         if (m != null)
         {
            peak = Number(m[1]);
         }
      }
      file.Close();
   }
   catch (err)
   {
   }
   return peak;
}

function SplitCsvLine(line)
{
   // splits one CSV line; fields may be quoted ("" is a quote inside a quoted field)
   var fields = new Array();
   var field = "";
   var quoted = false;
   for (var i = 0; i < line.length; i++)
   {
      var ch = line.charAt(i);
      if (quoted)
      {
         if (ch == "\"")
         {
            if (i + 1 < line.length && line.charAt(i + 1) == "\"") { field += "\""; i++; }
            else { quoted = false; }
         }
         else { field += ch; }
      }
      else if (ch == "\"") { quoted = true; }
      else if (ch == ",") { fields.push(field); field = ""; }
      else { field += ch; }
   }
   fields.push(field);
   return fields;
}

function RunPool(jobs)
{
   // Runs the jobs, keeping PoolSize programs running. With /M the slowest go first: a model never timed comes
   // before every timed one (its cost is unknown), then the longest recorded time first; ties keep folder order.
   // A model doesn't start if the recorded peaks of the running models plus its own would pass MemoryBudgetMB,
   // unless nothing else is running; a smaller model that fits may start ahead of it.
   // A model whose own peak is over the budget would never fit: it would wait while smaller models kept the pool
   // busy and then run alone at the very end (WebThickening, 2026-12-14). Such a model goes first of all, and
   // while one runs (or is about to start) half of the reserve may be used, so that small models can share the
   // computer with it. (Peaks are only a guide: a model's working set grows
   // when memory is free and is trimmed when it isn't. Duckabush_1 peaked at 4.7 GB on 2026-12-11 and 7.4 GB on
   // 2026-12-14.)
   var pending = jobs.slice(0);
   if (1 < PoolSize)
   {
      pending.sort(function (a, b)
      {
         var oa = IsOversize(a), ob = IsOversize(b);
         if (oa != ob) { return (oa ? -1 : 1); }
         var ta = (a.estSeconds < 0 ? Infinity : a.estSeconds);
         var tb = (b.estSeconds < 0 ? Infinity : b.estSeconds);
         if (ta != tb) { return (tb > ta ? 1 : -1); }
         return a.order - b.order;
      });

      for (var i = 0; i < pending.length && IsOversize(pending[i]); i++)
      {
         DisplayMessage("Starts first, using half of the memory reserve (recorded peak " + JobMB(pending[i]).toFixed(0) + " MB is over the memory budget): " + pending[i].file);
      }
   }

   if (!ExecuteCommands)
   {
      for (var i = 0; i < pending.length; i++)
      {
         var j = pending[i];
         DisplayMessage(j.cmd + (1 < PoolSize ? "   [" + (j.estSeconds < 0 ? "not timed" : (j.estSeconds / 60).toFixed(1) + " min") + ", " + JobMB(j).toFixed(0) + " MB" + (j.estMB < 0 ? " assumed" : "") + "]" : ""));
      }
      return;
   }

   while (true)
   {
      PollModels();

      while (RunningModels.length < PoolSize && pending.length != 0)
      {
         var runningMB = 0;
         var oversizeRunning = false;
         for (var r = 0; r < RunningModels.length; r++)
         {
            runningMB += RunningModels[r].estMB;
            if (RunningModels[r].oversize) { oversizeRunning = true; }
         }

         var pick = -1;
         for (var i = 0; i < pending.length; i++)
         {
            var limit = MemoryBudgetMB;
            if (oversizeRunning || IsOversize(pending[i]))
            {
               limit = Math.max(MemoryBudgetMB, AvailableMB - ReserveMB / 2);
            }
            if (RunningModels.length == 0 || MemoryBudgetMB <= 0 || runningMB + JobMB(pending[i]) <= limit)
            {
               pick = i;
               break;
            }
         }
         if (pick == -1)
         {
            break; // nothing fits until a running model finishes
         }

         var job = pending.splice(pick, 1)[0];
         DisplayMessage("Running" + (1 < PoolSize ? " (" + (RunningModels.length + 1) + " of " + PoolSize + ", about " + (runningMB + JobMB(job)).toFixed(0) + " MB)" : "") + ": " + job.cmd);
         DisplayMessage("");
         StartModel(job.cmd, "model", job, 1 < PoolSize);
      }

      if (pending.length == 0 && RunningModels.length == 0)
      {
         break;
      }
      WScript.Sleep(250);
   }
}

function RunToga(jobs)
{
   // TOGA models, one at a time, with the TOGA library; then the regression library again
   if (jobs.length == 0)
   {
      return;
   }

   SetTOGALibrary("TxDOTRegressionTest", "TxDOTRegressionTest");

   for (var i = 0; i < jobs.length; i++)
   {
      if (ExecuteCommands)
      {
         DisplayMessage("Running: " + jobs[i].cmd);
         DisplayMessage("");
         WaitForModel(StartModel(jobs[i].cmd, "model", jobs[i], false));
      }
      else
      {
         DisplayMessage(jobs[i].cmd);
      }
   }

   // Back to current testing library
   SetPGSuperLibrary(RunApps[0].name, NewCatalogServer, NewCatalogPublisher);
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
   if (SavedCatalogServer != "")
   {
      // the interrupted run couldn't restore the setting, so what is in the registry now is the regression library
      OldCatalogServer = SavedCatalogServer;
      OldCatalogPublisher = SavedCatalogPublisher;
   }
   if (TimingFile != null)
   {
      TimingFile.WriteLine("# library_server=" + OldCatalogServer); // for /C
      TimingFile.WriteLine("# library_publisher=" + OldCatalogPublisher);
   }

   // Run each application to set new server and publisher
   for (var a = 0; a < RunApps.length; a++)
   {
      SetPGSuperLibrary(RunApps[a].name, NewCatalogServer, NewCatalogPublisher);
   }
}

function SetPGSuperLibrary(app, server, publisher)
{
   var cmd = new String;
   cmd = Application + "/App=" + app + " /Configuration=\"" + server + "\":\"" + publisher + "\"";

   if(ExecuteCommands)
   {
       DisplayMessage("Running: "+ cmd);
       DisplayMessage("");
       WaitForModel(StartModel(cmd, "setup", SetupJob(cmd, app), false));
   }
   else
   {
       DisplayMessage(cmd);
   }
}

function SetupJob(cmd, app)
{
   var job = NewJob(cmd, app, "", "", "Configuration", "", "", "");
   job.estMB = 0; // doesn't count against the memory budget
   return job;
}

function SetTOGALibrary(server, publisher)
{
   var cmd = new String;
   cmd = Application + "/App=TOGA" + " /Configuration=\"" + server + "\":\"" + publisher + "\"";

   if(ExecuteCommands)
   {
       DisplayMessage("Running: "+ cmd);
       DisplayMessage("");
       WaitForModel(StartModel(cmd, "setup", SetupJob(cmd, "TOGA"), false));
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

      // Only this run's own results are deleted: the results of this run's models (.pgs and/or .spl,
      // and .toga with PGSuper), so a PGSuper-only or PGSplice-only run leaves the other's results alone.
      var models = new Object();
      var fm = new Enumerator(subFolder.Files);
      for (; !fm.atEnd(); fm.moveNext())
      {
         var modelName = new String(FSO.GetFileName(fm.item())).toLowerCase();
         var modelExt = modelName.substring(modelName.lastIndexOf("."));
         var isModel = (modelExt == ".toga" && RunsPGSuper);
         for (var a = 0; a < RunApps.length; a++)
         {
            if (modelExt == RunApps[a].ext.toLowerCase()) { isModel = true; }
         }
         if (isModel)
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
        if (FinishedModels[(folderName + "\\" + resultBase).toLowerCase()] === true)
        {
           continue; // /C: a result of the interrupted run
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

function CleanUpTest()
{
   if (Application === undefined)
   {
      return; // quitting before the program was found (e.g. /?): nothing was changed
   }

   if (KeepConfiguration)
   {
      return; // asked to leave it (/K)
   }

   // Restore registry to where it was before we started
   // (the applications share one library setting, so restoring it through the first is enough)
   SetPGSuperLibrary(RunApps === undefined ? AppName : RunApps[0].name, OldCatalogServer, OldCatalogPublisher);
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
         DisplayMessage("    /M             - Run several models at once: one per physical core, at most " + DefaultMaxPoolSize + ".");
         DisplayMessage("    /M:<n>         - Run n models at once.");
         DisplayMessage("                     The slowest models (times recorded by earlier runs) start first, and a model");
         DisplayMessage("                     doesn't start if the recorded peak memory of the running models plus its own");
         DisplayMessage("                     would pass the memory available when the run started, less " + ReserveMB + " MB for the");
         DisplayMessage("                     computer. A model whose own peak is over that starts first, and half of the " + ReserveMB + " MB");
         DisplayMessage("                     may be used while it runs.");
         DisplayMessage("    /L:<MB>        - Memory limit for the models running at once with /M, instead of the one above, to leave");
         DisplayMessage("                     memory for other programs. A model whose own peak is over it runs alone.");
         DisplayMessage("    /C             - Continue the last run if it was interrupted. Finished models are skipped and their");
         DisplayMessage("                     results kept. Use the same /A, /V and /P. Not possible if the programs have changed.");
         DisplayMessage("    /A<app>        - PGSuper (with TOGA), PGSplice, or All (both, in one pool; TOGA runs after the");
         DisplayMessage("                     others because it changes the shared library configuration). RunRegression.BAT uses All.");
         DisplayMessage("    /K             - Keep the library configuration at the end");
         DisplayMessage("");
         DisplayMessage("Timing: every run writes RegTiming_<computer>_<date>_<run>.csv in the RegressionTest folder");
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
              RunLabel = "ALL";
          }
          else if ( app=="PGSUPER" || app=="PGSPLICE" )
          {
              AppName = app;
              RunLabel = app;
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
       else if (s.charAt(1)=="L" || s.charAt(1)=="l")
       {
          var mb = (s.charAt(2) == ":" && 3 < s.length ? Number(s.substring(3)) : NaN);
          if (isNaN(mb) || mb < 1 || Math.floor(mb) != mb)
          {
             DisplayMessage("Invalid /L option - must be /L:n with n a whole number of megabytes");
             DisplayMessage("String was: \""+s+"\"");
             return 1;
          }
          MemoryLimitRequestedMB = mb;
       }
       else if (s.toUpperCase()=="/C" || s.toUpperCase()=="-C")
       {
          ContinueRun=true;
       }
       else if (s.charAt(1)=="M" || s.charAt(1)=="m")
       {
          // Run several models at once: /M (one per physical core) or /M:n
          RunMultipleFiles=true;
          if (2 < s.length)
          {
             var n = (s.charAt(2) == ":" ? Number(s.substring(3)) : NaN);
             if (isNaN(n) || n < 1 || Math.floor(n) != n)
             {
                DisplayMessage("Invalid /M option - must be /M or /M:n with n a whole number of at least 1");
                DisplayMessage("String was: \""+s+"\"");
                return 1;
             }
             PoolSizeRequested = n;
          }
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

function GetMachineInfo()
{
   // processor, physical cores and memory, from WMI (left blank or 0 if WMI isn't available)
   try
   {
      var wmi = GetObject("winmgmts:\\\\.\\root\\cimv2");
      var cpus = new Enumerator(wmi.ExecQuery("SELECT Name, NumberOfCores FROM Win32_Processor"));
      for (; !cpus.atEnd(); cpus.moveNext())
      {
         if (CpuName == "") { CpuName = new String(cpus.item().Name).replace(/^\s+|\s+$/g, ""); }
         PhysicalCores += Number(cpus.item().NumberOfCores);
      }
      var systems = new Enumerator(wmi.ExecQuery("SELECT TotalPhysicalMemory FROM Win32_ComputerSystem"));
      if (!systems.atEnd())
      {
         MemoryGB = (Number(systems.item().TotalPhysicalMemory) / (1024 * 1024 * 1024)).toFixed(1);
      }
      var os = new Enumerator(wmi.ExecQuery("SELECT FreePhysicalMemory FROM Win32_OperatingSystem"));
      if (!os.atEnd()) { AvailableMB = Number(os.item().FreePhysicalMemory) / 1024; } // reported in KB
   }
   catch (err)
   {
   }
   if (isNaN(PhysicalCores)) { PhysicalCores = 0; }
   if (isNaN(AvailableMB)) { AvailableMB = 0; }
}

function SetPoolSize()
{
   if (!RunMultipleFiles)
   {
      PoolSize = 1;
   }
   else if (0 < PoolSizeRequested)
   {
      PoolSize = PoolSizeRequested;
   }
   else if (0 < PhysicalCores)
   {
      PoolSize = Math.min(PhysicalCores, DefaultMaxPoolSize);
   }
   else
   {
      // no WMI: assume two logical processors per core
      PoolSize = Math.min(Math.max(1, Math.floor(Number(wsShell.ExpandEnvironmentStrings("%NUMBER_OF_PROCESSORS%")) / 2)), DefaultMaxPoolSize);
   }
   if (0 < MemoryLimitRequestedMB)
   {
      MemoryBudgetMB = MemoryLimitRequestedMB;
   }
   else
   {
      // at least half of what is free, for a computer with little memory
      MemoryBudgetMB = (0 < AvailableMB ? Math.floor(Math.max(AvailableMB - ReserveMB, 0.5 * AvailableMB)) : 0);
   }
   DisplayMessage("Running " + PoolSize + " model" + (PoolSize == 1 ? "" : "s") + " at once" +
                  (1 < PoolSize ? (0 < MemoryBudgetMB ? ", memory budget " + MemoryBudgetMB + " MB (" + (0 < MemoryLimitRequestedMB ? "from /L; " : "") + AvailableMB.toFixed(0) + " MB available)" : ", no memory budget (available memory unknown)") : ""));
}

function OpenTimingFile()
{
   var computer = wsShell.ExpandEnvironmentStrings("%COMPUTERNAME%");
   var stamp = startDate.getFullYear() + TwoDigits(startDate.getMonth() + 1) + TwoDigits(startDate.getDate()) + "_" +
               TwoDigits(startDate.getHours()) + TwoDigits(startDate.getMinutes()) + TwoDigits(startDate.getSeconds());
   var name = StartFolderSpec + "\\RegTiming_" + computer + "_" + stamp + "_" + RunLabel + ".csv";

   var programDate = "";
   try
   {
      programDate = TimeStamp(new Date(FSO.GetFile(Application.replace(/\s+$/, "")).DateLastModified));
   }
   catch (err)
   {
   }

   TimingFile = FSO.OpenTextFile(name, 2, true); // 2 = write new file
   // format 2 adds the app and peak_mb columns and the scheduler lines of the header
   TimingFile.WriteLine("# PGSuper regression timing, format 2");
   TimingFile.WriteLine("# run_start=" + TimeStamp(startDate));
   TimingFile.WriteLine("# computer=" + computer);
   TimingFile.WriteLine("# processor=" + CpuName);
   TimingFile.WriteLine("# physical_cores=" + (0 < PhysicalCores ? PhysicalCores : ""));
   TimingFile.WriteLine("# logical_processors=" + wsShell.ExpandEnvironmentStrings("%NUMBER_OF_PROCESSORS%"));
   TimingFile.WriteLine("# memory_gb=" + MemoryGB);
   TimingFile.WriteLine("# memory_available_mb=" + (0 < AvailableMB ? AvailableMB.toFixed(0) : ""));
   if (ContinuedFrom != "")
   {
      TimingFile.WriteLine("# continues=" + ContinuedFrom);
   }
   TimingFile.WriteLine("# application=" + RunLabel);
   TimingFile.WriteLine("# configuration=" + PGSuperVersion);
   TimingFile.WriteLine("# platform=" + PGSuperPlatform);
   TimingFile.WriteLine("# multiple_files=" + (RunMultipleFiles ? "yes" : "no"));
   TimingFile.WriteLine("# scheduler=pool (slowest first, memory budget)");
   TimingFile.WriteLine("# max_concurrency=" + PoolSize);
   TimingFile.WriteLine("# memory_budget_mb=" + (1 < PoolSize && 0 < MemoryBudgetMB ? MemoryBudgetMB : ""));
   TimingFile.WriteLine("# program=" + Application.replace(/\s+$/, ""));
   TimingFile.WriteLine("# program_date=" + programDate);
   TimingFile.WriteLine("# wbfl_commit=" + GitCommit(projectDir + "\\WBFL") + " (" + GitBranch(projectDir + "\\WBFL") + ")");
   TimingFile.WriteLine("# pgsuper_commit=" + GitCommit(projectDir + "\\PGSuper") + " (" + GitBranch(projectDir + "\\PGSuper") + ")");
   TimingFile.WriteLine("# bridgelink_commit=" + GitCommit(projectDir + "\\BridgeLink") + " (" + GitBranch(projectDir + "\\BridgeLink") + ")");
   TimingFile.WriteLine("seq,kind,app,folder,file,command,span,girder,background,running_at_start,start,end,elapsed_s,exit_code,peak_mb");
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

function StartModel(cmd, kind, job, bBackground)
{
   // Starts a program run without waiting; returns the record to wait on
   PollModels(); // record anything that has finished, so running_at_start is right
   var model = new Object();
   model.kind = kind;
   model.app = job.app;
   model.file = job.file;
   model.folder = job.folder;
   model.command = job.command;
   model.span = job.span;
   model.girder = job.girder;
   model.timingFile = job.timingFile;
   model.estMB = JobMB(job); // counts against the memory budget while it runs
   model.oversize = IsOversize(job); // while it runs, the limit is total physical memory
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

   // the peak memory TestAgent recorded, kept here so the next run can schedule by it after the .timing
   // files have been cleaned (blank for runs without a .timing file, e.g. TOGA)
   var peak = (model.timingFile != "" && FSO.FileExists(model.timingFile)) ? ReadPeakMB(model.timingFile) : -1;

   TimingSequence++;
   if (TimingFile != null)
   {
      TimingFile.WriteLine(TimingSequence + "," + CsvField(model.kind) + "," + CsvField(model.app) + "," + CsvField(model.folder) + "," + CsvField(model.file) + "," +
                           CsvField(model.command) + "," + CsvField(model.span) + "," + CsvField(model.girder) + "," +
                           (model.background ? 1 : 0) + "," + model.runningAtStart + "," +
                           TimeStamp(model.start) + "," + TimeStamp(endDate) + "," + elapsedSeconds.toFixed(1) + "," + exitCode + "," +
                           (0 <= peak ? peak.toFixed(0) : ""));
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

function DisplayMessage(msg)
{
   // could make this modal and add dialog-type messages for interactive mode
   WScript.Echo(msg);
}

