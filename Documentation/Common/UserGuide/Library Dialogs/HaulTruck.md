Haul Truck {#ug_library_dialogs_haul_truck}
==============================================
Haul truck parameters


Item | Description
-----|----------
Height of girder bottom above roadway | Enter the location of the bottom of the girder from the roadway surface directly above the roll center
Height of roll axis above roadway | Enter the location of the roll axis above the roadway surface
Truck Roll Stiffness | Enter the roll stiffness of the haul truck
Truck Width | Enter the center to center width of the truck wheels
Maximum distance between bunk points | Enter the typical threshold for the distance between the bunk points (the truck supports).
Maximum leading overhang (closest to cab) | Enter the typical threshold for the girder overhang at the leading end, closest to the cab of the truck.
Maximum girder weight | Enter the typical threshold for the weight of a girder carried by this haul truck.

Hauling Configuration Thresholds
---------------------------------
The maximum distance between bunk points, maximum leading overhang, and maximum girder weight are threshold values that describe the typical limits of the haul truck. They identify hauling configurations that warrant further evaluation. Exceeding a threshold does not necessarily mean the hauling configuration is unacceptable. Consult with local precast manufacturers and girder hauling companies to select threshold values and to evaluate the feasibility of configurations that exceed them.

### Specification Checking ###
When hauling is analyzed, the hauling configuration is compared to the threshold values. The specification check details list each value, its threshold, and whether the threshold is exceeded. Exceeding these thresholds does not, by itself, cause the specification check to fail and is not listed as a failure in the Specification Check Summary. Stresses and factors of safety during hauling are evaluated separately and can cause the specification check to fail.

### Design ###
The WSDOT hauling method selects a haul truck during design. The KDOT method doesn't use a haul truck, so a design with it keeps the truck that is assigned to the girder.

The threshold values also guide the automated girder design.

* **Maximum girder weight** is used to select candidate haul trucks. Trucks with a maximum girder weight equal to or greater than the weight of the girder are considered. If there are none, the design is attempted with a truck from the library even though its maximum girder weight is exceeded.
* **Maximum distance between bunk points** and **maximum leading overhang** limit the bunk point locations considered. If a hauling configuration that satisfies the factors of safety cannot be found, the design is attempted again without these two limits. The resulting design may exceed these thresholds.

> NOTE: Because these values influence haul truck selection and bunk point locations, changing them can change the design outcome.
