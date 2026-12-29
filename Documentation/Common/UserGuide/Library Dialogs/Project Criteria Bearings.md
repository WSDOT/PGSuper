Bearings {#ug_library_dialogs_project_criteria_bearings}
==============================================
Define project criteria related to bearings

Tapered Sole Plates [LRFD 14.8.2]
---------------
Check this option of the requirements for tapered sole plates are to be evaluated. If the inclination of the underside of the girder exceeds the specified threshold a warning will be added to the the specification check.

Enter the inclination of the underside of the girder to the horizontal threshold, in radians.

Reactions and Rotations
----------------------------------
Include dynamic load allowance (IM) [LRFD 14.4.1]. Check this option to include impact in the reactions and rotations reported for Bearing Design Parameters.

Combined Shear Strain [Method B]
----------------------------------

Uncheck the option to use signed contributions, including signed rotations. Opposing contributions can cancel; verify that the selected combination is appropriate for the project. The 1.75 amplification factor applies to cyclic strain contributions with either option.

Turning off absolute summation displays a warning dialog referencing AASHTO LRFD Commentary C14.7.5.3.3. The Status Center also displays a warning while Method B bearing checks use signed contributions, because opposing rotations can produce artificially low combined strains.

Live Load Deflection and Total Load
-----------------------------------
Maximum live load deflection [LRFD 14.7.5.3.6]. Enter the limit of the instantaneous live load deflection. It must be more than zero. LRFD suggests 0.125 inch, and some joints need a smaller limit. The bearing specification check and the Status Center use this limit, with the deflection of the selected method. Method A uses the average of the minimum and maximum shear modulus of the elastomer. Method B uses the minimum, so its deflection is the same or larger.

Maximum total load. Check this option to limit the total vertical load on a bearing. If it isn't checked, there is no check and no warning.
