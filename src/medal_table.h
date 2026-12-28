/* made by tools/racesim.c, see its top: tenths of a second for bronze, silver and gold in each race of race_table.h; 0 where points count */
static const uint16_t MEDALS[NUM_EVENTS][3] = {
    { 446, 416, 386 },    /* DOWNTOWN DASH */
    { 504, 467, 431 },    /* RING RUNNER */
    { 490, 457, 424 },    /* SIDE STREET SCRAMBLE */
    { 824, 772, 721 },    /* MARKET LOOP */
    { 917, 860, 804 },    /* NOODLE ROW LAPS */
    { 741, 695, 649 },    /* STATION SQUARE */
    { 148, 133, 118 },    /* AVENUE QUARTER */
    { 94, 84, 75 },    /* HARBOUR EIGHTH */
    { 0, 0, 0 },    /* HARBOUR SLIDE */
    { 0, 0, 0 },    /* GROUND FLOOR SWING */
    { 451, 419, 388 },    /* MIDNIGHT EXPRESS */
    { 446, 413, 381 },    /* UPTOWN BOLT */
    { 399, 369, 340 },    /* NEON ZIGZAG */
    { 942, 871, 801 },    /* ARCADE LAPS */
    { 741, 685, 629 },    /* SKYLINE LOOP */
    { 697, 642, 587 },    /* THREE HILLS */
    { 119, 109, 100 },    /* SOUTHBOUND QUARTER */
    { 78, 70, 63 },    /* NORTH RING EIGHTH */
    { 0, 0, 0 },    /* TICKET TO SLIDE */
    { 0, 0, 0 },    /* NEON SLIDE */
    { 540, 502, 465 },    /* GLASS TOWER RUN */
    { 621, 577, 533 },    /* CREST TO COAST */
    { 567, 527, 488 },    /* NIGHT COURIER */
    { 941, 872, 804 },    /* HIGH STREET LAPS */
    { 718, 664, 611 },    /* GRAND LOOP */
    { 804, 744, 684 },    /* FOUR CORNERS */
    { 102, 94, 87 },    /* TOP END */
    { 70, 64, 59 },    /* WEST RING EIGHTH */
    { 0, 0, 0 },    /* ROOFTOP SWING */
    { 0, 0, 0 },    /* SERPENT STACKS */
    { 553, 517, 482 },    /* THE LONG WAY DOWN */
    { 616, 577, 538 },    /* CITY LIMITS */
    { 598, 557, 517 },    /* LAST TRAIN HOME */
    { 956, 891, 826 },    /* CROWN CIRCUIT */
    { 1272, 1182, 1093 },    /* HALO LAPS */
    { 1290, 1200, 1111 },    /* KINGMAKER */
    { 99, 93, 88 },    /* MILLION DOLLAR MILE */
    { 67, 62, 57 },    /* EAST RING EIGHTH */
    { 0, 0, 0 },    /* SILK AND SMOKE */
    { 0, 0, 0 },    /* SHOWSTOPPER */
    { 326, 306, 286 },    /* HEAVY HAUL */
    { 526, 496, 467 },    /* LOADING BAY RUN */
    { 602, 566, 531 },    /* NIGHT SHIFT */
    { 712, 670, 629 },    /* DEPOT LAPS */
    { 873, 826, 779 },    /* DELIVERY ROUND */
    { 847, 801, 755 },    /* WAREHOUSE LOOP */
    { 142, 129, 116 },    /* TONNAGE */
    { 95, 85, 76 },    /* DOCKSIDE EIGHTH */
    { 0, 0, 0 },    /* LOOSE LOAD */
    { 0, 0, 0 },    /* FORKLIFT TANGO */
    { 572, 528, 484 },    /* FREIGHT TRAIN */
    { 585, 542, 500 },    /* HILL CLIMBER */
    { 549, 508, 467 },    /* OVERTIME */
    { 848, 779, 711 },    /* BIG RIG RING */
    { 881, 814, 747 },    /* QUARRY LAPS */
    { 927, 859, 791 },    /* ROADWORKS */
    { 123, 112, 101 },    /* HEAVYWEIGHT QUARTER */
    { 82, 74, 67 },    /* BALLAST EIGHTH */
    { 0, 0, 0 },    /* MUD AND NEON */
    { 0, 0, 0 },    /* SWINGING TAILGATE */
    { 542, 507, 472 },    /* STEEL PARADE */
    { 643, 601, 560 },    /* MOUNTAIN MOVER */
    { 518, 486, 454 },    /* BLACK CONVOY */
    { 904, 845, 786 },    /* FOUNDRY LAPS */
    { 824, 769, 714 },    /* HAMMER LOOP */
    { 737, 686, 636 },    /* IRON CROWN */
    { 105, 98, 92 },    /* FULL BOOST QUARTER */
    { 70, 64, 58 },    /* RAMPART EIGHTH */
    { 0, 0, 0 },    /* BULL IN THE RING */
    { 0, 0, 0 },    /* AVALANCHE */
    { 606, 568, 530 },    /* COLOSSUS */
    { 625, 585, 545 },    /* SKYFALL FREIGHT */
    { 627, 586, 546 },    /* THE LAST HAUL */
    { 1024, 953, 882 },    /* TITAN CIRCUIT */
    { 1323, 1234, 1146 },    /* GOLIATH LAPS */
    { 1091, 1014, 937 },    /* KING OF THE HILL */
    { 104, 95, 87 },    /* THUNDER QUARTER */
    { 68, 62, 57 },    /* LEVIATHAN EIGHTH */
    { 0, 0, 0 },    /* WRECKING BALLET */
    { 0, 0, 0 },    /* EARTHQUAKE */
    { 0, 0, 0 },    /* STREET DUEL */
    { 1290, 1212, 1135 },    /* BRISKO COLA CUP */
    { 0, 0, 0 },    /* KUROGAI TIRE SLIDE */
    { 721, 675, 629 },    /* KIKO SNACKS SPRINT */
    { 1544, 1450, 1356 },    /* MAGPIE MOBILE TROPHY */
    { 1247, 1149, 1052 },    /* ZENKA AUDIO NIGHT */
    { 0, 0, 0 },    /* PIXELHAUS DRIFT SHOW */
    { 1381, 1270, 1160 },    /* GRIPWORKS CHALLENGE */
    { 1295, 1203, 1112 },    /* HEXALUBE OIL CUP */
    { 1184, 1100, 1017 },    /* NITRONIX 200 */
    { 0, 0, 0 },    /* TURBINA COFFEE SLIDE */
    { 1525, 1412, 1300 },    /* NOVALUX NIGHT RACE */
    { 1238, 1144, 1050 },    /* GALLUCCI TROPHY */
    { 1642, 1522, 1402 },    /* AURELIO WATCHES CUP */
    { 0, 0, 0 },    /* VELOURIA SMOKE GALA */
    { 1822, 1688, 1554 },    /* SR64 MASTERS */
    { 2016, 1872, 1728 },    /* RACEWAY GRAND PRIX */
    { 1325, 1251, 1178 },    /* DUSTBOWL BBQ BASH */
    { 0, 0, 0 },    /* SOGGY WAFFLE SLIDE */
    { 1303, 1232, 1162 },    /* TIMBERJAW TOOLS CUP */
    { 1440, 1359, 1278 },    /* STEELHIDE BOOTS 100 */
    { 1182, 1094, 1006 },    /* OKTANIA TRUCK TROPHY */
    { 0, 0, 0 },    /* AXLEGRIND SKID NIGHT */
    { 1349, 1253, 1157 },    /* CRANKSHAFT RADIO CUP */
    { 1432, 1321, 1211 },    /* MAMMOTH FREIGHT 150 */
    { 1161, 1080, 1000 },    /* IRONMAW GYM CLASH */
    { 0, 0, 0 },    /* BLACK ANVIL BURNOUT */
    { 1287, 1196, 1105 },    /* GRANITE BANK CUP */
    { 1421, 1324, 1227 },    /* STRAUBEN HEAVY 200 */
    { 1263, 1176, 1090 },    /* GOLDEN OX CUP */
    { 0, 0, 0 },    /* SEISMO SLIDE GALA */
    { 1794, 1681, 1568 },    /* BRANNOCK BIG 300 */
    { 2093, 1949, 1806 },    /* RACEWAY COLOSSEUM */
    { 0, 0, 0 },    /* BOSS */
    { 495, 467, 439 },    /* COBBLE DASH */
    { 797, 750, 704 },    /* LANTERN LAPS */
    { 0, 0, 0 },    /* VINE STREET SLIDE */
    { 553, 518, 483 },    /* FIRST SWITCHBACK */
    { 1177, 1085, 994 },    /* WELL STREET LAPS */
    { 437, 407, 378 },    /* SHORELINE */
    { 1146, 1055, 965 },    /* MILL LANE LAPS */
    { 0, 0, 0 },    /* SNAKE CHARMER */
    { 659, 613, 568 },    /* PINE BARREN BOLT */
    { 1145, 1056, 967 },    /* SUMMIT RING */
    { 601, 560, 519 },    /* OVER THE TOP */
    { 944, 866, 788 },    /* WOODS AND VALE */
    { 0, 0, 0 },    /* HAIRPIN HAIKU */
    { 639, 593, 548 },    /* CANYON FEVER */
    { 857, 790, 723 },    /* MOONLIGHT TOUR */
    { 390, 365, 341 },    /* SKYLINE PLUNGE */
    { 1263, 1173, 1083 },    /* CHAPEL BELLS */
    { 0, 0, 0 },    /* SERPENT KING */
    { 590, 551, 513 },    /* THE WHOLE HILL */
    { 1665, 1540, 1416 },    /* GRAND HILL TOUR */
    { 506, 480, 455 },    /* WINE TRUCK RUN */
    { 1212, 1134, 1057 },    /* LOW ROAD LAPS */
    { 0, 0, 0 },    /* BARREL ROLL */
    { 497, 472, 448 },    /* TIMBER TRAIL */
    { 1192, 1126, 1061 },    /* MILLSTONE LAPS */
    { 455, 425, 395 },    /* BRAKE CHECK */
    { 1093, 1001, 910 },    /* LUMBER LAPS */
    { 0, 0, 0 },    /* LOOSE GRAVEL */
    { 512, 472, 433 },    /* LOW GEAR */
    { 1193, 1102, 1012 },    /* RIDGE RUNNERS */
    { 416, 391, 367 },    /* ROCKSLIDE */
    { 1071, 997, 924 },    /* QUIET VILLAGE */
    { 0, 0, 0 },    /* HEAVY SNAKE */
    { 617, 580, 543 },    /* SKY HAULER */
    { 886, 823, 760 },    /* TOUR DE FORCE */
    { 615, 577, 540 },    /* LANDSLIDE */
    { 1439, 1331, 1223 },    /* THUNDER VALE */
    { 0, 0, 0 },    /* TITAN TANGO */
    { 654, 613, 572 },    /* SUMMIT OR NOTHING */
    { 875, 814, 753 },    /* HILL COLOSSEUM */
    { 441, 406, 372 },    /* FIRST EXIT */
    { 1173, 1081, 990 },    /* RING ROAD ROOKIES */
    { 477, 438, 400 },    /* BAY BREEZE */
    { 696, 644, 592 },    /* COMMUTER CUP */
    { 1185, 1086, 987 },    /* ONCE AROUND */
    { 394, 365, 337 },    /* HARBOUR LIGHTS */
    { 983, 911, 840 },    /* FIVE K */
    { 593, 551, 510 },    /* NO SHOULDER */
    { 507, 470, 434 },    /* WESTERN CURVES */
    { 1930, 1789, 1648 },    /* LOOP THE LOOP */
    { 331, 306, 282 },    /* TUNNEL VISION */
    { 891, 825, 759 },    /* CITY IN THE MIRROR */
    { 565, 524, 484 },    /* LAST CALL FOR BOARDING */
    { 453, 420, 388 },    /* NORTHERN LIGHTS */
    { 1736, 1609, 1483 },    /* ORBIT */
    { 345, 323, 302 },    /* SOUND BARRIER */
    { 1708, 1587, 1467 },    /* THREE HUNDRED CLUB */
    { 553, 516, 480 },    /* RED EYE EXPRESS */
    { 757, 707, 657 },    /* MIDNIGHT TO DAWN */
    { 1710, 1587, 1464 },    /* THE BIG LOOP */
    { 475, 442, 409 },    /* WIDE LOAD */
    { 1175, 1095, 1015 },    /* TOLL ROAD */
    { 445, 413, 382 },    /* EIGHTEEN GEARS */
    { 751, 700, 650 },    /* AIR FREIGHT */
    { 1172, 1094, 1017 },    /* MILES AND MILES */
    { 389, 358, 327 },    /* CONVOY */
    { 1042, 959, 876 },    /* TRUCK STOP TROPHY */
    { 543, 496, 449 },    /* OVERSIZE */
    { 895, 830, 766 },    /* LONG HAUL */
    { 2029, 1872, 1716 },    /* RING OF DIESEL */
    { 365, 341, 318 },    /* STEEL TIDE */
    { 911, 848, 785 },    /* HEAVY ORBIT */
    { 583, 543, 504 },    /* CARGO HOLD */
    { 553, 516, 480 },    /* JACKKNIFE */
    { 1794, 1668, 1542 },    /* GRAVITY WELL */
    { 470, 434, 398 },    /* BATTERING RAM */
    { 1780, 1650, 1521 },    /* THE GREAT WHEEL */
    { 573, 535, 497 },    /* RUNWAY GIANTS */
    { 785, 735, 685 },    /* LEVIATHAN ROAD */
    { 1780, 1653, 1526 },    /* END OF THE ROAD */
    { 145, 131, 117 },    /* WHEELS UP */
    { 1441, 1320, 1199 },    /* STUDENT PILOT 500 */
    { 0, 0, 0 },    /* CLEARED FOR TAKEOFF */
    { 1311, 1216, 1122 },    /* HOLDING PATTERN */
    { 234, 211, 189 },    /* HALF MILE HIGH */
    { 116, 106, 97 },    /* STANDBY PASSENGERS */
    { 1211, 1121, 1031 },    /* LEFT TURN CLUB */
    { 0, 0, 0 },    /* FLIGHT LEVEL ONE */
    { 1116, 1029, 943 },    /* INFIELD OF DREAMS */
    { 188, 172, 156 },    /* TAILWIND */
    { 103, 95, 87 },    /* FIRST CLASS */
    { 1444, 1336, 1228 },    /* FULL THROTTLE 500 */
    { 0, 0, 0 },    /* JET LAG */
    { 912, 844, 776 },    /* FINAL APPROACH */
    { 164, 150, 137 },    /* HEADWIND */
    { 98, 91, 85 },    /* SUPERSONIC */
    { 1765, 1637, 1509 },    /* THE STREET RACER 500 */
    { 0, 0, 0 },    /* MACH ONE */
    { 937, 874, 811 },    /* GRAND DEPARTURE */
    { 157, 146, 136 },    /* AFTERBURNER */
    { 147, 133, 119 },    /* EXCESS BAGGAGE */
    { 1414, 1331, 1248 },    /* TUG OF WAR 500 */
    { 0, 0, 0 },    /* GROUND CREW */
    { 1345, 1251, 1158 },    /* BAGGAGE CLAIM */
    { 237, 215, 193 },    /* HEAVY LIFT */
    { 124, 113, 102 },    /* CARGO DOOR */
    { 1260, 1166, 1073 },    /* FUEL TRUCK 500 */
    { 0, 0, 0 },    /* LONG RUNWAY */
    { 1165, 1075, 986 },    /* LAYOVER */
    { 197, 180, 163 },    /* BLACK BOX */
    { 106, 98, 90 },    /* JUMBO */
    { 1488, 1383, 1279 },    /* THUNDERBOWL 500 */
    { 0, 0, 0 },    /* WIDE BODY */
    { 941, 872, 803 },    /* FENCE TO FENCE */
    { 168, 155, 142 },    /* FOUR ENGINES */
    { 105, 96, 88 },    /* TERMINAL VELOCITY */
    { 1822, 1697, 1572 },    /* THE HEAVY 500 */
    { 0, 0, 0 },    /* TOUCHDOWN */
    { 983, 913, 844 },    /* WORLD TOUR */
    { 166, 153, 140 },    /* LAST DEPARTURE */
    { 487, 459, 432 },    /* MILLBROOK DAIRY DASH */
    { 857, 807, 757 },    /* OLD TOWN BAKERY CUP */
    { 0, 0, 0 },    /* LEMONCELLO SLIDE */
    { 857, 807, 758 },    /* COPPER KETTLE TROPHY */
    { 444, 413, 383 },    /* PINECONE OUTFITTERS RUN */
    { 1069, 984, 900 },    /* LANTERN FESTIVAL CUP */
    { 0, 0, 0 },    /* VINTNER'S DRIFT */
    { 1041, 954, 867 },    /* CLOUDBERRY CLASSIC */
    { 599, 558, 517 },    /* ALPENGLOW SPRINT */
    { 1375, 1273, 1171 },    /* STRAUBEN HILL TROPHY */
    { 0, 0, 0 },    /* SAFFRON SMOKE NIGHT */
    { 1400, 1285, 1170 },    /* GOLDEN GOAT CUP */
    { 590, 551, 513 },    /* OBSERVATORY PRIZE */
    { 1687, 1569, 1451 },    /* GRAND CRU MASTERS */
    { 0, 0, 0 },    /* VELVET VINE GALA */
    { 1665, 1540, 1416 },    /* GALLUCCI HILL CLASSIC */
    { 570, 536, 503 },    /* HAYBALE HUSTLE */
    { 879, 834, 789 },    /* TRACTOR SUPPLY CUP */
    { 0, 0, 0 },    /* MUDDY BOOTS SLIDE */
    { 880, 834, 788 },    /* GRANDPA'S CIDER 100 */
    { 464, 432, 401 },    /* SAWMILL SCRAMBLE */
    { 1199, 1105, 1011 },    /* QUARRY STONE CUP */
    { 0, 0, 0 },    /* BOULDER BEER DRIFT */
    { 1112, 1029, 946 },    /* ORYX MOUNTAIN TROPHY */
    { 620, 582, 544 },    /* AVALANCHE RESCUE RUN */
    { 971, 900, 829 },    /* BLACKSMITH CUP */
    { 0, 0, 0 },    /* BIG BARREL BURNOUT */
    { 1421, 1322, 1224 },    /* SUMMIT STEEL TROPHY */
    { 612, 574, 537 },    /* MOUNTAIN KING PRIZE */
    { 1756, 1637, 1518 },    /* IRON VINEYARD CUP */
    { 0, 0, 0 },    /* THUNDERHEAD GALA */
    { 1731, 1611, 1491 },    /* BRANNOCK HILL GIANT */
    { 1441, 1320, 1199 },    /* SKYBITE SNACKS 400 */
    { 1260, 1181, 1103 },    /* LOST LUGGAGE LAPS */
    { 588, 543, 498 },    /* DUTY FREE DASH */
    { 1311, 1216, 1122 },    /* WINDSOCK TROPHY */
    { 1600, 1481, 1363 },    /* JETSTREAM COLA 500 */
    { 1666, 1534, 1402 },    /* AISLE SEAT CUP */
    { 446, 414, 383 },    /* WINDOW SEAT SPRINT */
    { 1019, 945, 871 },    /* KAZE AVIATION TROPHY */
    { 1795, 1660, 1526 },    /* ZENKA SPEED WEEK */
    { 1495, 1383, 1271 },    /* SONIC LOUNGE CUP */
    { 444, 411, 378 },    /* RED EYE COFFEE RUN */
    { 1783, 1650, 1517 },    /* HALCYON ENDURANCE */
    { 1840, 1707, 1574 },    /* NITRONIX 600 */
    { 1918, 1785, 1652 },    /* PLATINUM WINGS CUP */
    { 390, 363, 336 },    /* PRIVATE JET SPRINT */
    { 1851, 1724, 1597 },    /* WORLD TERMINAL GRAND PRIX */
    { 1414, 1331, 1248 },    /* FORKLIFT KINGS 300 */
    { 1345, 1251, 1158 },    /* CARGO CULT CUP */
    { 538, 499, 461 },    /* CATERING VAN SPRINT */
    { 1291, 1217, 1143 },    /* DE-ICER TROPHY */
    { 1662, 1539, 1416 },    /* OKTANIA TANKER 400 */
    { 1165, 1075, 986 },    /* RUNWAY SWEEPERS CUP */
    { 519, 479, 439 },    /* TOW BAR SPRINT */
    { 1083, 992, 901 },    /* HOSHU LOGISTICS TROPHY */
    { 1849, 1719, 1589 },    /* MAMMOTH AIR 500 */
    { 1537, 1424, 1312 },    /* HANGAR DOORS CUP */
    { 411, 382, 354 },    /* FIRE TRUCK SPRINT */
    { 1837, 1703, 1569 },    /* NORDEN FREIGHT TROPHY */
    { 1901, 1770, 1639 },    /* IRONSIDE 600 */
    { 2024, 1887, 1750 },    /* HEAVY WEATHER CUP */
    { 451, 419, 387 },    /* MAXIMUM TAKEOFF WEIGHT */
    { 1941, 1802, 1663 },    /* AIRPORT COLOSSUS */
    { 0, 0, 0 },    /* CAUGHT ON CAMERA */
    { 0, 0, 0 },    /* SMILE FOR THE FLASH */
    { 0, 0, 0 },    /* NO SPEED LIMIT */
    { 0, 0, 0 },    /* OFF THE CLOCK */
    { 0, 0, 0 },    /* OVER THE LIMIT */
    { 0, 0, 0 },    /* RUNAWAY TRUCK */
    { 0, 0, 0 },    /* BRAKES ARE OPTIONAL */
    { 0, 0, 0 },    /* MASS TIMES VELOCITY */
    { 728, 689, 650 },    /* MUDHOUND PUPPY CUP */
    { 1414, 1340, 1267 },    /* GRITTY'S GRANOLA CUP */
    { 824, 779, 734 },    /* TIMBERLINE TENTS STAGE */
    { 1777, 1676, 1575 },    /* MUDHOUND ROOKIE TROPHY */
    { 782, 730, 678 },    /* LUGNUT TIRES STAGE */
    { 1606, 1489, 1373 },    /* PINE TAR SOAP CUP */
    { 1604, 1479, 1354 },    /* ROOSTERTAIL RADIO CUP */
    { 1737, 1609, 1481 },    /* MUDHOUND TROPHY */
    { 1717, 1599, 1482 },    /* FLAP AND SKID CUP */
    { 677, 634, 591 },    /* HIGH BANK LUMBER STAGE */
    { 1489, 1383, 1278 },    /* DUSTDEVIL FILTERS CUP */
    { 1755, 1636, 1517 },    /* MUDHOUND MASTERS */
    { 699, 659, 620 },    /* SIDEWAYS SPRINGS STAGE */
    { 2112, 1978, 1845 },    /* GRAVEL PIT GRAND PRIX */
    { 2313, 2165, 2017 },    /* MIDNIGHT PINES CUP */
    { 1611, 1507, 1404 },    /* MUDHOUND WORLD FINAL */
    { 746, 710, 674 },    /* MUDHOUND BIG PUP CUP */
    { 1453, 1379, 1305 },    /* STUMP PULLER CUP */
    { 846, 803, 761 },    /* PORTABLE SAWMILL STAGE */
    { 1830, 1735, 1641 },    /* MUDHOUND HAULERS TROPHY */
    { 820, 764, 708 },    /* TOW STRAP STAGE */
    { 1681, 1548, 1416 },    /* BEDROCK LINERS CUP */
    { 1672, 1552, 1432 },    /* CAMP STOVE CHILI CUP */
    { 1683, 1569, 1456 },    /* MUDHOUND TITAN TROPHY */
    { 1806, 1691, 1576 },    /* LOGJAM LAGER CUP */
    { 700, 654, 608 },    /* LOW RANGE GEAR STAGE */
    { 1631, 1528, 1426 },    /* DIGGER RENTALS CUP */
    { 1694, 1587, 1480 },    /* MUDHOUND MAMMOTHS */
    { 733, 690, 648 },    /* LANDSLIDE LIFTS STAGE */
    { 2206, 2064, 1923 },    /* IRON SHOVEL GRAND PRIX */
    { 2264, 2118, 1973 },    /* MONSTER MUD CUP */
    { 1793, 1685, 1578 },    /* MUDHOUND TOP DOG */
    { 0, 0, 0 },    /* SLOW ROASTED 7 */
    { 0, 0, 0 },    /* MIDNIGHT NOODLE 13 */
    { 0, 0, 0 },    /* PIT CREW PIZZA 8 */
    { 0, 0, 0 },    /* THERMOS KING 15 */
    { 0, 0, 0 },    /* GRIPWORKS HALF DISTANCE */
    { 0, 0, 0 },    /* EVERGLOW BATTERY 500 */
    { 0, 0, 0 },    /* KUROGAI TIRE SPRINT */
    { 0, 0, 0 },    /* THE LONG LEFT TURN */
    { 0, 0, 0 },    /* TRUCK STOP BREAKFAST */
    { 0, 0, 0 },    /* ALL YOU CAN HAUL */
    { 0, 0, 0 },    /* BIG RIG BUFFET */
    { 0, 0, 0 },    /* OVERTIME PAY 400 */
    { 0, 0, 0 },    /* TIMBERJAW TWO TANKER */
    { 0, 0, 0 },    /* MIDNIGHT FREIGHT 500 */
    { 0, 0, 0 },    /* STEELHIDE STAMPEDE */
    { 0, 0, 0 },    /* LAST TRUCK STANDING */
};
