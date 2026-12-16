///////////////////////////////////////////////////
//
// RegTimingSummary.js
// Summarizes the timing data of a regression run (Part 1, step 1.0 of the COM migration plan).
//
// Reads a RegTiming_<computer>_<date>_<app>.csv file written by RunRegression.js (one row per program run)
// and the .timing files TestAgent writes next to each model's results (time of each test step, start-up,
// peak memory). Run with /? for help.
//
// cscript RegTimingSummary.js                       summarizes the newest RegTiming file in this folder
// cscript RegTimingSummary.js /F:<csv> [/F:<csv>]   summarizes the named file(s) together (e.g. PGSuper and PGSplice run side by side)
// cscript RegTimingSummary.js /C:<csv>              also compares with an earlier run
// cscript RegTimingSummary.js /O:<txt>              also writes the summary to a file
//
///////////////////////////////////////////////////

var FSO = new ActiveXObject("Scripting.FileSystemObject");
var ScriptFolder = FSO.GetParentFolderName(WScript.ScriptFullName);

var Files = new Array();
var CompareFile = "";
var OutputFile = "";
var Output = new Array();

if (!ParseCommandLine())
{
   WScript.Quit(1);
}

if (Files.length == 0)
{
   var newest = NewestTimingFile();
   if (newest == "")
   {
      Echo("No RegTiming_*.csv file found in " + ScriptFolder);
      WScript.Quit(1);
   }
   Files.push(newest);
   // a run started with /AAll writes one file per application, started within moments of each other
   var partners = PartnerTimingFiles(newest);
   for (var p = 0; p < partners.length; p++)
   {
      Files.push(partners[p]);
   }
}

var run = LoadRun(Files);
Report(run);

if (CompareFile != "")
{
   var previous = LoadRun([CompareFile]);
   Compare(previous, run);
}

if (OutputFile != "")
{
   var f = FSO.OpenTextFile(OutputFile, 2, true);
   for (var i = 0; i < Output.length; i++)
   {
      f.WriteLine(Output[i]);
   }
   f.Close();
}

WScript.Quit(0);

// --------------------- loading ------------------

function LoadRun(fileNames)
{
   var run = new Object();
   run.files = fileNames;
   run.headers = new Array(); // one object of name/value pairs per file
   run.rows = new Array();    // every program run (models and setup)
   run.models = new Array();  // model rows only, each with its TestAgent timing (if any)

   for (var f = 0; f < fileNames.length; f++)
   {
      var header = new Object();
      run.headers.push(header);
      var columns = null;
      var file = FSO.OpenTextFile(fileNames[f], 1);
      while (!file.AtEndOfStream)
      {
         var line = file.ReadLine();
         if (line.length == 0)
         {
            continue;
         }
         if (line.charAt(0) == "#")
         {
            var eq = line.indexOf("=");
            if (eq != -1)
            {
               header[Trim(line.substring(1, eq))] = Trim(line.substring(eq + 1));
            }
            continue;
         }
         var fields = SplitCsv(line);
         if (columns == null)
         {
            columns = fields;
            continue;
         }
         var row = new Object();
         for (var c = 0; c < columns.length; c++)
         {
            row[columns[c]] = (c < fields.length ? fields[c] : "");
         }
         // format 2 (the job pool) runs both applications in one file and names each row's application
         row.application = (row.app !== undefined && row.app != "") ? row.app : header["application"];
         row.startTime = ParseTime(row.start);
         row.endTime = ParseTime(row.end);
         row.elapsed = Number(row.elapsed_s);
         run.rows.push(row);
         if (row.kind == "model")
         {
            row.timing = LoadTestTiming(TimingFileName(row));
            run.models.push(row);
         }
      }
      file.Close();
   }
   return run;
}

function TimingFileName(row)
{
   // TestAgent names the timing file after the results file: <model>.timing for /TestR,
   // <model>@<command>_<span>_<girder>.timing for the Tx commands
   var file = row.file;
   var dot = file.lastIndexOf(".");
   var base = (dot == -1 ? file : file.substring(0, dot));
   if (row.command == "TestR" || row.command == "XBRTest")
   {
      return base + ".timing";
   }
   return base + "@" + row.command + "_" + row.span + "_" + row.girder + ".timing";
}

function LoadTestTiming(fileName)
{
   if (!FSO.FileExists(fileName))
   {
      return null; // TOGA and XBRate tests don't write one
   }
   var timing = new Object();
   timing.header = new Object();
   timing.steps = new Array();
   var columns = null;
   var file = FSO.OpenTextFile(fileName, 1);
   while (!file.AtEndOfStream)
   {
      var line = file.ReadLine();
      if (line.length == 0)
      {
         continue;
      }
      if (line.charAt(0) == "#")
      {
         var eq = line.indexOf("=");
         if (eq != -1)
         {
            timing.header[Trim(line.substring(1, eq))] = Trim(line.substring(eq + 1));
         }
         continue;
      }
      var fields = line.split(",");
      if (columns == null)
      {
         columns = fields;
         continue;
      }
      var step = new Object();
      for (var c = 0; c < columns.length; c++)
      {
         step[columns[c]] = fields[c];
      }
      step.seconds = Number(step.seconds);
      timing.steps.push(step);
   }
   file.Close();
   timing.startToTest = HeaderNumber(timing.header, "process_start_to_test_s");
   timing.testTotal = HeaderNumber(timing.header, "test_total_s");
   timing.peakMB = HeaderNumber(timing.header, "peak_working_set_mb");
   // processor seconds during the test, from the process's cycle count (TestAgent timing format 2);
   // -1 for older files, whose cpu_user_s/cpu_kernel_s (GetProcessTimes) report about half the real time
   timing.testCpu = (timing.header["test_cpu_s"] == undefined) ? -1 : HeaderNumber(timing.header, "test_cpu_s");
   return timing;
}

// --------------------- the report ------------------

function Report(run)
{
   Echo("=== Regression timing summary ===");
   for (var f = 0; f < run.files.length; f++)
   {
      var h = run.headers[f];
      Echo("");
      Echo("File: " + run.files[f]);
      Echo("  " + h["application"] + ", " + h["configuration"] + " " + h["platform"] + ", started " + h["run_start"] + ", ended " + (h["run_end"] ? h["run_end"] : "(not finished)"));
      Echo("  Computer " + h["computer"] + ": " + h["processor"] + ", " + h["logical_processors"] + " logical processors, " + h["memory_gb"] + " GB");
      Echo("  /M: " + h["multiple_files"] + " (at most " + h["max_concurrency"] + " at once)");
      Echo("  WBFL " + h["wbfl_commit"] + ", PGSuper " + h["pgsuper_commit"] + ", BridgeLink " + h["bridgelink_commit"]);
      Echo("  Program " + h["program"] + " (" + h["program_date"] + ")");
   }

   // totals
   var span = RunSpan(run.rows);
   var work = 0, setup = 0, failed = 0, withTiming = 0;
   for (var i = 0; i < run.rows.length; i++)
   {
      var r = run.rows[i];
      if (r.kind == "model")
      {
         work += r.elapsed;
         if (r.exit_code != "0") { failed++; }
         if (r.timing != null) { withTiming++; }
      }
      else
      {
         setup += r.elapsed;
      }
   }
   Echo("");
   Echo("--- Totals ---");
   Echo("  Models run:                    " + run.models.length + " (" + withTiming + " with TestAgent timing; " + failed + " with a non-zero exit code)");
   Echo("  Total work (sum of model times): " + Minutes(work));
   Echo("  Configuration runs:            " + Minutes(setup));
   Echo("  Elapsed (first start to last end): " + Minutes(span));
   Echo("  Average models running at once:    " + (span > 0 ? (work / span).toFixed(2) : "-"));

   // concurrency profile
   var profile = ConcurrencyProfile(run.rows);
   Echo("");
   Echo("--- Share of elapsed time by number of programs running ---");
   for (var level = 0; level < profile.length; level++)
   {
      if (profile[level] >= 3) // skip levels that add up to less than the 0.1 min the table shows
      {
         Echo("  " + Pad(level, 3) + " running: " + Pad(Minutes(profile[level]), 12) + "  " + Percent(profile[level], span));
      }
   }

   // where the time goes inside the program
   var startup = 0, test = 0, other = 0, n = 0;
   for (var i = 0; i < run.models.length; i++)
   {
      var t = run.models[i].timing;
      if (t == null) { continue; }
      n++;
      startup += Math.max(t.startToTest, 0);
      test += t.testTotal;
      other += Math.max(run.models[i].elapsed - t.startToTest - t.testTotal, 0);
   }
   Echo("");
   Echo("--- Where the time goes (" + n + " models with TestAgent timing) ---");
   Echo("  Program start-up and opening the file: " + Pad(Minutes(startup), 12) + "  " + Percent(startup, startup + test + other));
   Echo("  Tests:                                 " + Pad(Minutes(test), 12) + "  " + Percent(test, startup + test + other));
   Echo("  Closing the program (the rest):        " + Pad(Minutes(other), 12) + "  " + Percent(other, startup + test + other));

   // processor use during the tests: 100% means the program's thread was running the whole time;
   // less means it waited (for the disk, a lock, or a processor when many programs run at once)
   var cpu = 0, cpuTests = 0, nCpu = 0;
   for (var i = 0; i < run.models.length; i++)
   {
      var t = run.models[i].timing;
      if (t == null || t.testCpu < 0) { continue; }
      nCpu++;
      cpu += t.testCpu;
      cpuTests += t.testTotal;
   }
   if (0 < nCpu)
   {
      Echo("  Processor use during the tests:        " + Pad(Percent(cpu, cpuTests), 12) + "  (" + nCpu + " models with cycle counts)");
   }

   // time per step
   var steps = StepTotals(run.models);
   Echo("");
   Echo("--- Time per test step, all models (first call pays for shared work such as the analysis models) ---");
   Echo("  " + PadRight("Step", 20) + Pad("Total", 12) + Pad("Share", 8) + Pad("Calls", 8) + Pad("First calls", 14) + Pad("Later calls", 14));
   for (var i = 0; i < steps.length; i++)
   {
      var s = steps[i];
      Echo("  " + PadRight(s.name, 20) + Pad(Minutes(s.total), 12) + Pad(Percent(s.total, test), 8) + Pad(s.calls, 8) + Pad(Minutes(s.first), 14) + Pad(Minutes(s.later), 14));
   }

   // time per folder
   var folders = FolderTotals(run.models);
   Echo("");
   Echo("--- Time per folder ---");
   Echo("  " + PadRight("Folder", 36) + Pad("Models", 8) + Pad("Total", 12) + Pad("Share", 8) + Pad("Average", 10));
   for (var i = 0; i < folders.length; i++)
   {
      var fo = folders[i];
      Echo("  " + PadRight(fo.name, 36) + Pad(fo.count, 8) + Pad(Minutes(fo.total), 12) + Pad(Percent(fo.total, work), 8) + Pad(Minutes(fo.total / fo.count), 10));
   }

   // slowest models
   var sorted = run.models.slice(0);
   sorted.sort(function (a, b) { return b.elapsed - a.elapsed; });
   Echo("");
   Echo("--- Slowest 25 models ---");
   Echo("  " + Pad("Time", 10) + Pad("Start-up", 10) + Pad("Tests", 10) + Pad("CPU use", 9) + Pad("Peak MB", 9) + "  " + "Command  Model");
   for (var i = 0; i < Math.min(25, sorted.length); i++)
   {
      var m = sorted[i];
      var t = m.timing;
      Echo("  " + Pad(Minutes(m.elapsed), 10) + Pad(t ? Minutes(t.startToTest) : "-", 10) + Pad(t ? Minutes(t.testTotal) : "-", 10) +
           Pad((t && 0 <= t.testCpu) ? Percent(t.testCpu, t.testTotal) : "-", 9) +
           Pad(t ? t.peakMB.toFixed(0) : "-", 9) + "  " + PadRight(m.command, 8) + " " + ShortName(m.file));
   }

   // memory
   var peaks = new Array();
   for (var i = 0; i < run.models.length; i++)
   {
      if (run.models[i].timing != null) { peaks.push(run.models[i].timing.peakMB); }
   }
   peaks.sort(function (a, b) { return a - b; });
   if (peaks.length != 0)
   {
      Echo("");
      Echo("--- Peak memory per model (working set) ---");
      Echo("  median " + peaks[Math.floor(peaks.length / 2)].toFixed(0) + " MB, 95th percentile " + peaks[Math.floor(peaks.length * 0.95)].toFixed(0) + " MB, largest " + peaks[peaks.length - 1].toFixed(0) + " MB");
   }
}

function Compare(previous, current)
{
   Echo("");
   Echo("=== Compared with " + previous.files.join(", ") + " ===");
   var workP = 0, workC = 0;
   for (var i = 0; i < previous.models.length; i++) { workP += previous.models[i].elapsed; }
   for (var i = 0; i < current.models.length; i++) { workC += current.models[i].elapsed; }
   var spanP = RunSpan(previous.rows), spanC = RunSpan(current.rows);
   Echo("  Total work: " + Minutes(workP) + " -> " + Minutes(workC) + " (" + Change(workP, workC) + ")");
   Echo("  Elapsed:    " + Minutes(spanP) + " -> " + Minutes(spanC) + " (" + Change(spanP, spanC) + ")");

   var stepsP = StepTotals(previous.models), stepsC = StepTotals(current.models);
   var lookup = new Object();
   for (var i = 0; i < stepsP.length; i++) { lookup[stepsP[i].name] = stepsP[i].total; }
   Echo("");
   Echo("  Time per step:");
   for (var i = 0; i < stepsC.length; i++)
   {
      var before = lookup[stepsC[i].name] ? lookup[stepsC[i].name] : 0;
      Echo("    " + PadRight(stepsC[i].name, 20) + Pad(Minutes(before), 12) + " -> " + Pad(Minutes(stepsC[i].total), 12) + "  " + Change(before, stepsC[i].total));
   }

   // biggest changes per model
   var byKey = new Object();
   for (var i = 0; i < previous.models.length; i++)
   {
      var m = previous.models[i];
      byKey[m.command + "|" + m.file] = m.elapsed;
   }
   var changes = new Array();
   for (var i = 0; i < current.models.length; i++)
   {
      var m = current.models[i];
      var key = m.command + "|" + m.file;
      if (byKey[key] != undefined)
      {
         changes.push({ file: m.file, command: m.command, before: byKey[key], after: m.elapsed });
      }
   }
   changes.sort(function (a, b) { return Math.abs(b.after - b.before) - Math.abs(a.after - a.before); });
   Echo("");
   Echo("  Largest changes per model:");
   for (var i = 0; i < Math.min(15, changes.length); i++)
   {
      var c = changes[i];
      Echo("    " + Pad(Minutes(c.before), 10) + " -> " + Pad(Minutes(c.after), 10) + "  " + PadRight(c.command, 8) + " " + ShortName(c.file));
   }
}

// --------------------- calculations ------------------

function RunSpan(rows)
{
   var first = null, last = null;
   for (var i = 0; i < rows.length; i++)
   {
      if (first == null || rows[i].startTime < first) { first = rows[i].startTime; }
      if (last == null || last < rows[i].endTime) { last = rows[i].endTime; }
   }
   return (first == null ? 0 : (last - first) / 1000.0);
}

function ConcurrencyProfile(rows)
{
   // seconds spent with 0, 1, 2, ... programs running, from the first start to the last end
   var events = new Array();
   for (var i = 0; i < rows.length; i++)
   {
      events.push({ t: rows[i].startTime, d: 1 });
      events.push({ t: rows[i].endTime, d: -1 });
   }
   events.sort(function (a, b) { return a.t - b.t || a.d - b.d; });
   var profile = new Array();
   var level = 0;
   for (var i = 0; i < events.length; i++)
   {
      if (0 < i)
      {
         var dt = (events[i].t - events[i - 1].t) / 1000.0;
         while (profile.length <= level) { profile.push(0); }
         profile[level] += dt;
      }
      level += events[i].d;
   }
   return profile;
}

function StepTotals(models)
{
   var lookup = new Object();
   var list = new Array();
   for (var i = 0; i < models.length; i++)
   {
      var t = models[i].timing;
      if (t == null) { continue; }
      for (var j = 0; j < t.steps.length; j++)
      {
         var s = t.steps[j];
         if (s.depth != "0") { continue; } // nested steps are already in their parent's time
         var e = lookup[s.step];
         if (e == undefined)
         {
            e = { name: s.step, total: 0, calls: 0, first: 0, later: 0 };
            lookup[s.step] = e;
            list.push(e);
         }
         e.total += s.seconds;
         e.calls++;
         if (s.first_call == "1") { e.first += s.seconds; } else { e.later += s.seconds; }
      }
   }
   list.sort(function (a, b) { return b.total - a.total; });
   return list;
}

function FolderTotals(models)
{
   var lookup = new Object();
   var list = new Array();
   for (var i = 0; i < models.length; i++)
   {
      var name = models[i].application + ": " + (models[i].folder == "" ? "(top)" : models[i].folder);
      var e = lookup[name];
      if (e == undefined)
      {
         e = { name: name, count: 0, total: 0 };
         lookup[name] = e;
         list.push(e);
      }
      e.count++;
      e.total += models[i].elapsed;
   }
   list.sort(function (a, b) { return b.total - a.total; });
   return list;
}

// --------------------- helpers ------------------

function NewestTimingFile()
{
   var newest = "", newestDate = null;
   var files = new Enumerator(FSO.GetFolder(ScriptFolder).Files);
   for (; !files.atEnd(); files.moveNext())
   {
      var f = files.item();
      if (/^RegTiming_.*\.csv$/i.test(f.Name) && (newestDate == null || newestDate < f.DateLastModified))
      {
         newest = f.Path;
         newestDate = f.DateLastModified;
      }
   }
   return newest;
}

// RegTiming files of the other application started within 10 minutes of this one (RunRegression /AAll)
function PartnerTimingFiles(path)
{
   var result = new Array();
   var name = FSO.GetFileName(path);
   var m = /^RegTiming_(.*)_(\d{8})_(\d{6})_([^_]+)\.csv$/i.exec(name);
   if (m == null)
   {
      return result;
   }
   var t0 = StampSeconds(m[2], m[3]);
   var files = new Enumerator(FSO.GetFolder(ScriptFolder).Files);
   for (; !files.atEnd(); files.moveNext())
   {
      var f = files.item();
      var n = /^RegTiming_(.*)_(\d{8})_(\d{6})_([^_]+)\.csv$/i.exec(f.Name);
      if (n != null && n[1] == m[1] && n[4].toUpperCase() != m[4].toUpperCase() && Math.abs(StampSeconds(n[2], n[3]) - t0) <= 600)
      {
         result.push(f.Path);
      }
   }
   return result;
}

function StampSeconds(ymd, hms)
{
   var d = new Date(Number(ymd.substr(0,4)), Number(ymd.substr(4,2)) - 1, Number(ymd.substr(6,2)), Number(hms.substr(0,2)), Number(hms.substr(2,2)), Number(hms.substr(4,2)));
   return d.getTime() / 1000;
}

function SplitCsv(line)
{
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
         else
         {
            field += ch;
         }
      }
      else if (ch == "\"")
      {
         quoted = true;
      }
      else if (ch == ",")
      {
         fields.push(field);
         field = "";
      }
      else
      {
         field += ch;
      }
   }
   fields.push(field);
   return fields;
}

function ParseTime(text)
{
   // yyyy-mm-dd hh:mm:ss.sss -> milliseconds
   var m = /^(\d+)-(\d+)-(\d+) (\d+):(\d+):(\d+)\.(\d+)$/.exec(text);
   if (m == null) { return 0; }
   return new Date(Number(m[1]), Number(m[2]) - 1, Number(m[3]), Number(m[4]), Number(m[5]), Number(m[6]), Number(m[7])).getTime();
}

function HeaderNumber(header, name)
{
   var v = header[name];
   return (v == undefined || v == "") ? 0 : Number(v);
}

function Trim(s) { return new String(s).replace(/^\s+|\s+$/g, ""); }

function Minutes(seconds)
{
   if (typeof seconds != "number") { return seconds; }
   return (seconds / 60.0).toFixed(1) + " min";
}

function Percent(part, whole) { return whole > 0 ? (100.0 * part / whole).toFixed(1) + "%" : "-"; }

function Change(before, after) { return before > 0 ? ((after - before) >= 0 ? "+" : "") + (100.0 * (after - before) / before).toFixed(1) + "%" : "new"; }

function Pad(value, width)
{
   var s = new String(value);
   while (s.length < width) { s = " " + s; }
   return s;
}

function PadRight(value, width)
{
   var s = new String(value);
   while (s.length < width) { s = s + " "; }
   return s;
}

function ShortName(path)
{
   var i = path.indexOf("\\Current\\");
   return i == -1 ? path : path.substring(i + 9);
}

function Echo(text)
{
   WScript.Echo(text);
   Output.push(text);
}

function ParseCommandLine()
{
   var args = WScript.Arguments;
   for (var i = 0; i < args.Count(); i++)
   {
      var s = new String(args(i));
      var opt = s.substring(0, 3).toUpperCase();
      if (s == "/?" || s == "-?")
      {
         WScript.Echo("RegTimingSummary.js - summarizes regression timing data");
         WScript.Echo("  /F:<csv>  a RegTiming_*.csv file (repeat to combine runs, e.g. PGSuper and PGSplice side by side);");
         WScript.Echo("            default: the newest one in " + ScriptFolder + ", with the other application's file from the same /AAll run");
         WScript.Echo("  /C:<csv>  an earlier run to compare with");
         WScript.Echo("  /O:<txt>  also write the summary to this file");
         return false;
      }
      else if (opt == "/F:" || opt == "-F:")
      {
         Files.push(s.substring(3));
      }
      else if (opt == "/C:" || opt == "-C:")
      {
         CompareFile = s.substring(3);
      }
      else if (opt == "/O:" || opt == "-O:")
      {
         OutputFile = s.substring(3);
      }
      else
      {
         WScript.Echo("Error - bad command line parameter: " + s + " (use /? for help)");
         return false;
      }
   }
   return true;
}
