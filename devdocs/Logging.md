Logging {#logging}
==================
# Introduction
PGSuper has two kinds of diagnostic log.

Log | Compiled into | Default | How to turn it on or off
----|---------------|---------|-------------------------
Agent logs | Debug builds (`ENABLE_LOGGING`) | On in Debug builds | Change the `ENABLE_LOGGING` preprocessor definition and rebuild
Designer log | All builds (`ENABLE_DESIGN_LOGGING`) | On in Debug builds, **off in Release builds** | Set the `PGS_DESIGN_LOG` environment variable

Release builds don't write any log unless `PGS_DESIGN_LOG=1` is set.

Logging doesn't change analysis or design results.

# Agent Logs
## Enabling the Agent Logs
Agent logs are compiled in when `ENABLE_LOGGING` is defined. It is defined in the Debug configuration of these projects:

AnalysisAgent, Beams, BridgeAgent, EngAgent, GraphingAgent, PgsExt, ProjectAgent, psgLib, ReportAgent, SpecAgent, TestAgent, TxDOTAgent, WSDOTAgent

It isn't defined in any Release configuration. The EngAgent Release configuration has `xENABLE_LOGGING`, which is turned off by the leading `x`. To turn on the agent logs in a Release build, remove the `x` or add `ENABLE_LOGGING` to the project's preprocessor definitions. Rebuild the project after changing it. There is no run-time setting for the agent logs.

## Log Files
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

## Writing to an Agent Log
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

# Designer Log
The girder designer writes its own log. See @ref designer_log for the log format, how to read it, and how to write to it.

## Enabling the Designer Log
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
