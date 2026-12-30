Logging {#logging}
==================
> **Status (December 2026): decided, and being implemented.** "The session log" works today. The categories of PGSuper are being added: `PGS.Edits` and `PGS.Designer` are in place, and the separate agent logs are gone.

# The session log
BridgeLink writes a log for every session, in Release builds too:

`%APPDATA%\BridgeLink\Logs\BridgeLink_<date>_<time>_<process>.log`

Help > Open Log Folder shows it. Help > Create Problem Report puts it in a zip file with the project, the crash dumps and the versions (WBFL's page "Logging", "Problem reports"). Command line runs write to the `CommandLine` folder inside `Logs`. WBFL's page "Logging" describes the files, the severities, the macros and the settings.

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

# Designer log
The designer writes to `PGS.Designer`. It also keeps a file for each project, in the format that @ref designer_log describes.

Level | What it has | For
------|-------------|----
Info | Decisions and their reasons: a check that failed, a changed concrete strength, a restart, giving up | Engineers. The "Design history" section of the design outcome report shows these
Debug | How the design got there | Developers and support
Trace | Detailed calculations | Developers, when asked for

`PGS_DESIGN_LOG`, `PGS_DESIGN_LOG_FILE` and `PGS_DESIGN_LOG_DETAIL` are for the file. The session log gets the decisions (Info) without any setting.

# The agent logs are gone
The separate log of each agent (`AnalysisAgent.log`, `EngAgent.log`, ...) has been removed, with `ENABLE_LOGGING` and these macros of `IFace/Tools.h`: `DECLARE_LOGFILE`, `CREATE_LOGFILE`, `CLOSE_LOGFILE`, `LOG`, `LOGX`, `LOG_EXECUTION_TIME`, `DECLARE_SHARED_LOGFILE`, `SHARED_LOGFILE`, `LOGFILE` and `LOGGER`.

An extension agent that uses them removes the first three. It uses `WBFL_LOG` in place of `LOG`, and `WBFL_LOG_TIMED` in place of `LOG_EXECUTION_TIME`.

## Designer Log
The girder designer also writes a log file of its own, if it is asked to. See @ref designer_log for the log format, how to read it, and how to write to it.

### Enabling the Designer Log
The designer log is compiled into all builds if `ENABLE_DESIGN_LOGGING` is defined. It is defined in `EngAgent/DesignLog.h`. Comment out that line to remove designer logging from the build.

The file is controlled at run time with environment variables. It is opened when the first design starts, so set the variables before starting PGSuper or BridgeLink. The commands are different in Command Prompt (`set PGS_DESIGN_LOG=1`) and PowerShell (`$env:PGS_DESIGN_LOG = "1"`). In PowerShell, `set` doesn't set an environment variable. See @ref designer_log for examples.

Variable | Values | Description
---------|--------|------------
`PGS_DESIGN_LOG` | `1` or `0` | Turns the log file on or off. When it isn't set, the file is written in Debug builds and not in Release builds.
`PGS_DESIGN_LOG_FILE` | path | Name and location of the log file. When it isn't set, the log is `Designer_x64.log` in the current working folder. It can be a folder and can use the `{project}`, `{projectdir}`, `{timestamp}`, and `{pid}` tokens. See @ref designer_log.
`PGS_DESIGN_LOG_DETAIL` | `1` or `0` | Also writes detailed calculations, such as moment capacity details at every POI. Off by default.

Any value that doesn't start with `0` turns a setting on.

Debug builds write the designer log by default. If several designs run in the same folder at the same time, such as during a regression test run, set `PGS_DESIGN_LOG=0`, or set `PGS_DESIGN_LOG_FILE` to a folder so each project gets its own file.

The designer code uses `DLOG` and the other macros in `DesignLog.h`. The design tools and handling checkers write to the log they are given. During a design, that is the designer log. When code outside the designer calls them, such as `DesignLifting` and `DesignHauling` in `CEngAgentImp`, they are given `AGENT_LOGGER_FOR_DESIGN_TOOLS`. It is a log that discards everything.
