Logging {#logging}
==================
> **Status (December 2026): decided, and being implemented.** "The session log" works today. The categories of PGSuper are planned. Until they are in place, the agent logs and the environment variables of the designer log, described at the end, are still in use.

# The session log
BridgeLink writes a log for every session, in Release builds too:

`%APPDATA%\BridgeLink\Logs\BridgeLink_<date>_<time>_<process>.log`

Help > Open Log Folder shows it. Command line runs write to the `CommandLine` folder inside `Logs`. WBFL's page "Logging" describes the files, the severities, the macros and the settings.

When a request fails, the log also gets the details that were recorded just before it, even if they weren't asked for. So a user only has to send the log, and doesn't have to repeat the problem with more logging turned on.

Logging doesn't change analysis or design results.

# Categories (planned)
Every line has a category, so details can be turned on for one part of the program.

Category | What it has
---------|------------
`PGS.Project` | Opening and saving
`PGS.Edits` | Changes to the input. Refused changes are warnings
`PGS.Events` | Which events were sent, and to how many receivers
`PGS.Status` | Problems that appear in the Status Center, or are corrected
`PGS.Bridge`, `PGS.Analysis`, `PGS.Engineer`, `PGS.Spec`, ... | One for each agent
`PGS.Designer` | How a design was reached
`PGS.Plugins` | Importers, exporters, extension agents and beam factories
`TOGA` | TOGA

# Turning on details
On the command line of BridgeLink:

Setting | Effect
--------|-------
`/v` | Everything at Debug
`/v:PGS.Analysis=Debug` | Only the analysis agent
`/v:PGS.Designer=Trace` | The designer, with all calculations

The environment variable `WBFL_LOG` takes the same settings: `WBFL_LOG=PGS.Analysis=Debug;PGS.Designer=Trace`.

# Writing to the log
~~~{.cpp}
WBFL_LOG(_T("PGS.Analysis"), Debug, _T("{} load cases for girder line {}"), nCases, gdrLineIdx);
WBFL_LOG_TIMED(_T("PGS.Analysis"), _T("BuildModel"));   // how long the block took
~~~

- Use the category of your agent.
- Don't log an exception that you throw. The code that ends the request logs it.
- Put what is repeated many times, such as every POI, at Trace.

# Designer log (planned)
The designer writes to `PGS.Designer`. It keeps a file for each project, in the format that @ref designer_log describes.

Level | What it has | For
------|-------------|----
Info | Decisions and their reasons: a check that failed, a changed concrete strength, a restart, giving up | Engineers. The "Design history" section of the design outcome report shows these
Debug | How the design got there | Developers and support
Trace | Detailed calculations | Developers, when asked for

`PGS_DESIGN_LOG`, `PGS_DESIGN_LOG_FILE` and `PGS_DESIGN_LOG_DETAIL` keep working.

# Until then: agent logs and the designer log
The agent logs will be removed. Their useful lines become Debug lines in the category of the agent.

## Agent Logs
### Enabling the Agent Logs
Agent logs are compiled in when `ENABLE_LOGGING` is defined. It is defined in the Debug configuration of these projects:

AnalysisAgent, Beams, BridgeAgent, EngAgent, GraphingAgent, PgsExt, ProjectAgent, psgLib, ReportAgent, SpecAgent, TestAgent, TxDOTAgent, WSDOTAgent

It isn't defined in any Release configuration. The EngAgent Release configuration has `xENABLE_LOGGING`, which is turned off by the leading `x`. To turn on the agent logs in a Release build, remove the `x` or add `ENABLE_LOGGING` to the project's preprocessor definitions. Rebuild the project after changing it. There is no run-time setting for the agent logs.

### Log Files
Each object that calls `CREATE_LOGFILE(name)` writes `name.log`. The name has no folder, so the file is in the current working folder. It is replaced each time it is opened.

File | Written by
-----|-----------
`AnalysisAgent.log` | `CAnalysisAgentImp`
`BridgeAgent.log` | `CBridgeAgentImp`
`EngAgent.log` | `CEngAgentImp`
`LoadRating.log` | `pgsLoadRater`
`MomentCapacity.log` | `pgsMomentCapacityEngineer`
`SpecAgent.log` | `CSpecAgentImp`
`TxDOTAgent.log` | `CTxDOTAgentImp`
`WSDOTAgent.log` | `CWSDOTAgentImp`

### Writing to an Agent Log
The macros are in `IFace/Tools.h`. When `ENABLE_LOGGING` isn't defined, they do nothing, and `LOG_EXECUTION_TIME(x)` runs `x` without timing it.

Macro | Use
------|----
`DECLARE_LOGFILE` | Declares the log in a class (`m_Log`)
`CREATE_LOGFILE(name)` | Opens `name.log`
`CLOSE_LOGFILE` | Closes the log
`LOG(x)` | Writes a line. `x` is a stream expression
`LOGX(x)` | Writes a line that starts with the source file and line number
`LOG_EXECUTION_TIME(x)` | Runs `x` and logs how long it took, in seconds
`DECLARE_SHARED_LOGFILE`, `SHARED_LOGFILE`, `LOGFILE`, `LOGGER` | Pass a log to helper objects

Code that only exists for an agent log should be inside `#if defined ENABLE_LOGGING`.

## Designer Log
The girder designer writes its own log. See @ref designer_log for the log format, how to read it, and how to write to it.

### Enabling the Designer Log
The designer log is compiled into all builds when `ENABLE_DESIGN_LOGGING` is defined. It is defined in `EngAgent/DesignLog.h`. Comment out that line to remove designer logging from the build.

It is controlled at run time with environment variables. The log is opened when the first design starts, so set the variables before starting PGSuper or BridgeLink. The commands are different in Command Prompt (`set PGS_DESIGN_LOG=1`) and PowerShell (`$env:PGS_DESIGN_LOG = "1"`). In PowerShell, `set` doesn't set an environment variable. See @ref designer_log for examples.

Variable | Values | Description
---------|--------|------------
`PGS_DESIGN_LOG` | `1` or `0` | Turns the designer log on or off. When it isn't set, the log is on in Debug builds (`ENABLE_LOGGING`) and off in Release builds.
`PGS_DESIGN_LOG_FILE` | path | Name and location of the log file. When it isn't set, the log is `Designer_x64.log` in the current working folder. It can be a folder and can use the `{project}`, `{projectdir}`, `{timestamp}`, and `{pid}` tokens. See @ref designer_log.
`PGS_DESIGN_LOG_DETAIL` | `1` or `0` | Also writes detailed calculations, such as moment capacity details at every POI. Off by default.

Any value that doesn't start with `0` turns a setting on.

Debug builds write the designer log by default. If several designs run in the same folder at the same time, such as during a regression test run, set `PGS_DESIGN_LOG=0`, or set `PGS_DESIGN_LOG_FILE` to a folder so each project gets its own file.

The designer code uses `DLOG` and the other macros in `DesignLog.h`, not `LOG`. The design tools and handling checkers write to the log they are given. During a design, that is the designer log. When code outside the designer calls them, such as `DesignLifting` and `DesignHauling` in `CEngAgentImp`, they are given `AGENT_LOGGER_FOR_DESIGN_TOOLS`. That is `EngAgent.log` in builds with `ENABLE_LOGGING`, and a log that discards everything in other builds.
