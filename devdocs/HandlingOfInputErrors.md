Handling of Input "Errors" in PGSuper {#handling_of_input_errors}
====================================================================

In general, computer programs are intolerant and arrogant. Most programs consider it a "user error" or an "input error" when given input data that they cannot handle. These types of situations are typically rectified by an "error dialog" that rudely gets in your face until the data is changed to the program's liking (or until you give up and use another program). In fact, these "errors" are typically not due to a mistake made by the user, but by the program's inability to perform the task at hand.

This is not to say that programs should just quietly accept data that it can't deal with and blindly calculate and report results based on them. Users must be informed if their input creates physically impossible situations, surpasses known limitations of the program, or just doesn't make sense. However, we believe that problems with input data should be presented in a more tactful and productive manner. Our solutions to handling input "errors" are given below.

# Types of Input Errors
The best way to avoid erroneous input data is simply to make it impossible for users to enter bad data. However, this is practically impossible for all but the most trivial programs. If we are to deal with input errors, we must first know where they come from. For our purposes, we have categorized errors into three categories: 1) Simple Errors, 2) Suspicious Errors, and 3) Complex Errors.

Simple Errors are straightforward and can be detected and prevented directly at the time of input. An example of a simple error is if the user input a negative modulus of elasticity, or a negative span length. Another example of a simple error is a syntax error (e.g., entering "abc" as a floating point value). Errors of this type are typically restricted to a single dialog and can be rejected directly in the dialog that they are entered in.

Suspicious Errors represent data that is possible, but not within the normal range expected. An example of this would be an 85 degree skew angle, or an elastic modulus of concrete of 30ksi. These values may be mathematically possible, but are not practical in the real world. In these cases, we will want to inform the user that something may be wrong, but still allow him to continue his work.

Complex Errors stem from problems caused by dependencies on other data. An example is a temporary support that is removed before the segments it carries are connected. Each input is fine on its own, but they don't fit together. The user may be about to change the other one, and should not be harassed by the program getting in his face about it.

Some complex errors leave a bridge that can't be built at all, such as pier 1 down station from pier 3. The views and analyses have nothing to work with then. These are only allowed while an edit is in progress: a user who moves the entire bridge changes the station of every pier in the bridge dialog, and the order of the piers is checked when the dialog is closed.

# What the Program Does with Each Type
This table connects the types of errors to the rules in @ref error_handling, which has the details for developers.

Type | Example | When it is checked | What happens
-----|---------|--------------------|-------------
Simple | A negative span length, "abc" for a number | When it is entered | Refused. Nothing changes
Complex, and the bridge can't be built | Piers out of order | When the edit is complete, such as OK in a dialog | The edit is refused as a whole
Complex, and the bridge can be built | A temporary support that is removed too early | After the edit | Kept, and listed in the Status Center
Suspicious | An 85 degree skew angle | After the edit | Kept, and listed in the Status Center

The rules are the same for a dialog, a script, an importer and a plug-in. *(The program is being changed to work this way. Until then, most of the checks for simple errors are only in the dialogs.)*

# Dealing With Simple Errors
The program should deal with simple errors immediately. It should not be possible to close a dialog if it has "abc" in a field that requires a floating-point number, or a negative value is input where it makes no sense. These types of errors are trapped directly at the dialog level. The ProjectAgent refuses the same values from scripts and plug-ins, which don't have a dialog.

# Dealing with Suspicious and Complex Errors - The Status Center
In the preceding paragraphs, we have decided that users should not be forced into dealing with suspicious and complex errors immediately. This means that we need a user interface element that serves to remind users that problem(s) exist, but does not force them to fix them immediately if they don't want to. This is the purpose of the Status Center.

The Status Center has two main viewable elements in the user interface: A color bar in the Status Bar of the main application window, and a modeless dialog that displays active status items. It is also accessible from the main menu via View | Status Center.

## Status Center Color Bar
The Status Center Color Bar is located in the far right side of the status bar for the main window and is visible at all times while the application is running. The color bar, as shown in Figure 1, is filled with a color representing the state of the input data for the current project. The Status Bar also displays the total number of status items waiting in the status queue as shown in the figure below.

![Figure 1 - Status Color Bar](InputErrors_StatusColorBar.png)

There are four possible states that can be represented by the color bar as shown in the following table

Color | Status Level | Description
------|--------------|------------
![](InputErrors_StatusColor_Green.png) | 1 | All input data is within normal operating parameters. Informational messages may be in the status center and are signified by the starburst mentioned below.
![](InputErrors_StatusColor_Cyan.png) | 2 | Input data is unusual or suspect, but analyses can be run.
![](InputErrors_StatusColor_Yellow.png) | 3 | Input data is out of range for one or more analyses (or plug-ins), but model can be viewed, exported, and processed by some analyses. Analyses with problems cannot be run.
![](InputErrors_StatusColor_Red.png) | 4 | Input data represents model that is physically impossible (e.g., negative span length). One or more views may not be able to display their data. Must be fixed in order to update views (should never happen).

Table 1 - Status Bar Color States

### Color Bar Mouse Interactions
The color bar supports limited mouse interactions as shown in the table below.

Action | Result
-------|-------
Pause mouse-over or Single Click | Display tooltip showing most recent, highest-level message in status queue, or "Status OK" if green.
Double Click | Bring up Status Center dialog

## Status Center Dialog
The Status Center dialog is a modeless dialog that can be access by double clicking on the Status Color Bar or via View | Status Center on the main menu.

![Figure 2 - Status Center Dialog](InputErrors_StatusCenterDialog.png){html: width=900}

The Status Center dialog contains a list box of status items. Each status item represents an issue with the current input data. Issues are listed in order of relative importance (as determined by the system).

Double click an item to see its details: the message and, for some items, what can be done about it. *Go to input* opens the window with the data, if the item has one. Information and warnings can be removed. An error stays until its cause is gone.

Some problems have more than one solution, and the engineer has to choose. The most important example is a bridge that is outside of the range of applicability of the live load distribution factor equations. The choices are to ignore the limits, to use the lever rule where a limit is exceeded, to use the lever rule for all factors, or to enter the factors. The program never makes this choice.

A script or another program without windows can read the same items and make the same choices. @ref WBFL_EAF_StatusCenter tells how to post an item. The functions in `PgsExt/InputStatus.h` make an item for a part of the input, such as a girder, a pier or a load.
