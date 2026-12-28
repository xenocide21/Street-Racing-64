/* made by tools/racesim.c, see its top: tenths of a second for bronze, silver and gold in each race of race_table.h; 0 where points count */
static const uint16_t MEDALS[NUM_EVENTS][3] = {
    { 460, 429, 399 },    /* DOWNTOWN DASH */
    { 520, 483, 446 },    /* RING RUNNER */
    { 505, 471, 438 },    /* SIDE STREET SCRAMBLE */
    { 863, 809, 756 },    /* MARKET LOOP */
    { 969, 909, 850 },    /* NOODLE ROW LAPS */
    { 774, 725, 677 },    /* STATION SQUARE */
    { 148, 133, 118 },    /* AVENUE QUARTER */
    { 94, 84, 75 },    /* HARBOUR EIGHTH */
    { 0, 0, 0 },    /* HARBOUR SLIDE */
    { 0, 0, 0 },    /* GROUND FLOOR SWING */
    { 475, 441, 408 },    /* MIDNIGHT EXPRESS */
    { 468, 434, 400 },    /* UPTOWN BOLT */
    { 421, 390, 359 },    /* NEON ZIGZAG */
    { 997, 922, 848 },    /* ARCADE LAPS */
    { 777, 718, 659 },    /* SKYLINE LOOP */
    { 736, 677, 618 },    /* THREE HILLS */
    { 119, 109, 100 },    /* SOUTHBOUND QUARTER */
    { 78, 70, 63 },    /* NORTH RING EIGHTH */
    { 0, 0, 0 },    /* TICKET TO SLIDE */
    { 0, 0, 0 },    /* NEON SLIDE */
    { 566, 526, 487 },    /* GLASS TOWER RUN */
    { 647, 602, 557 },    /* CREST TO COAST */
    { 595, 554, 513 },    /* NIGHT COURIER */
    { 1002, 928, 854 },    /* HIGH STREET LAPS */
    { 754, 700, 646 },    /* GRAND LOOP */
    { 851, 796, 741 },    /* FOUR CORNERS */
    { 102, 94, 87 },    /* TOP END */
    { 70, 64, 59 },    /* WEST RING EIGHTH */
    { 0, 0, 0 },    /* ROOFTOP SWING */
    { 0, 0, 0 },    /* SERPENT STACKS */
    { 576, 540, 505 },    /* THE LONG WAY DOWN */
    { 642, 602, 563 },    /* CITY LIMITS */
    { 621, 580, 540 },    /* LAST TRAIN HOME */
    { 1009, 947, 886 },    /* CROWN CIRCUIT */
    { 1340, 1255, 1171 },    /* HALO LAPS */
    { 1363, 1272, 1182 },    /* KINGMAKER */
    { 99, 93, 88 },    /* MILLION DOLLAR MILE */
    { 67, 62, 57 },    /* EAST RING EIGHTH */
    { 0, 0, 0 },    /* SILK AND SMOKE */
    { 0, 0, 0 },    /* SHOWSTOPPER */
    { 339, 318, 297 },    /* HEAVY HAUL */
    { 548, 517, 487 },    /* LOADING BAY RUN */
    { 629, 593, 558 },    /* NIGHT SHIFT */
    { 755, 711, 668 },    /* DEPOT LAPS */
    { 924, 875, 827 },    /* DELIVERY ROUND */
    { 899, 853, 807 },    /* WAREHOUSE LOOP */
    { 142, 129, 116 },    /* TONNAGE */
    { 95, 85, 76 },    /* DOCKSIDE EIGHTH */
    { 0, 0, 0 },    /* LOOSE LOAD */
    { 0, 0, 0 },    /* FORKLIFT TANGO */
    { 593, 548, 504 },    /* FREIGHT TRAIN */
    { 617, 572, 527 },    /* HILL CLIMBER */
    { 574, 532, 490 },    /* OVERTIME */
    { 886, 816, 746 },    /* BIG RIG RING */
    { 928, 859, 791 },    /* QUARRY LAPS */
    { 986, 914, 843 },    /* ROADWORKS */
    { 123, 112, 101 },    /* HEAVYWEIGHT QUARTER */
    { 82, 74, 67 },    /* BALLAST EIGHTH */
    { 0, 0, 0 },    /* MUD AND NEON */
    { 0, 0, 0 },    /* SWINGING TAILGATE */
    { 571, 534, 498 },    /* STEEL PARADE */
    { 669, 625, 581 },    /* MOUNTAIN MOVER */
    { 548, 514, 481 },    /* BLACK CONVOY */
    { 959, 897, 835 },    /* FOUNDRY LAPS */
    { 874, 816, 758 },    /* HAMMER LOOP */
    { 774, 720, 667 },    /* IRON CROWN */
    { 105, 98, 92 },    /* FULL BOOST QUARTER */
    { 70, 64, 58 },    /* RAMPART EIGHTH */
    { 0, 0, 0 },    /* BULL IN THE RING */
    { 0, 0, 0 },    /* AVALANCHE */
    { 634, 592, 551 },    /* COLOSSUS */
    { 657, 614, 572 },    /* SKYFALL FREIGHT */
    { 659, 616, 574 },    /* THE LAST HAUL */
    { 1077, 1002, 928 },    /* TITAN CIRCUIT */
    { 1403, 1312, 1221 },    /* GOLIATH LAPS */
    { 1142, 1062, 983 },    /* KING OF THE HILL */
    { 104, 95, 87 },    /* THUNDER QUARTER */
    { 68, 62, 57 },    /* LEVIATHAN EIGHTH */
    { 0, 0, 0 },    /* WRECKING BALLET */
    { 0, 0, 0 },    /* EARTHQUAKE */
    { 0, 0, 0 },    /* STREET DUEL */
    { 1391, 1305, 1219 },    /* BRISKO COLA CUP */
    { 0, 0, 0 },    /* KUROGAI TIRE SLIDE */
    { 769, 720, 671 },    /* KIKO SNACKS SPRINT */
    { 1663, 1559, 1455 },    /* MAGPIE MOBILE TROPHY */
    { 1331, 1231, 1132 },    /* ZENKA AUDIO NIGHT */
    { 0, 0, 0 },    /* PIXELHAUS DRIFT SHOW */
    { 1489, 1375, 1262 },    /* GRIPWORKS CHALLENGE */
    { 1384, 1287, 1191 },    /* HEXALUBE OIL CUP */
    { 1268, 1182, 1096 },    /* NITRONIX 200 */
    { 0, 0, 0 },    /* TURBINA COFFEE SLIDE */
    { 1651, 1528, 1405 },    /* NOVALUX NIGHT RACE */
    { 1342, 1240, 1138 },    /* GALLUCCI TROPHY */
    { 1749, 1635, 1522 },    /* AURELIO WATCHES CUP */
    { 0, 0, 0 },    /* VELOURIA SMOKE GALA */
    { 1967, 1838, 1710 },    /* SR64 MASTERS */
    { 2163, 2021, 1879 },    /* RACEWAY GRAND PRIX */
    { 1427, 1347, 1267 },    /* DUSTBOWL BBQ BASH */
    { 0, 0, 0 },    /* SOGGY WAFFLE SLIDE */
    { 1400, 1326, 1252 },    /* TIMBERJAW TOOLS CUP */
    { 1535, 1448, 1361 },    /* STEELHIDE BOOTS 100 */
    { 1278, 1182, 1086 },    /* OKTANIA TRUCK TROPHY */
    { 0, 0, 0 },    /* AXLEGRIND SKID NIGHT */
    { 1444, 1342, 1240 },    /* CRANKSHAFT RADIO CUP */
    { 1552, 1430, 1309 },    /* MAMMOTH FREIGHT 150 */
    { 1244, 1161, 1079 },    /* IRONMAW GYM CLASH */
    { 0, 0, 0 },    /* BLACK ANVIL BURNOUT */
    { 1396, 1303, 1210 },    /* GRANITE BANK CUP */
    { 1530, 1429, 1328 },    /* STRAUBEN HEAVY 200 */
    { 1371, 1279, 1188 },    /* GOLDEN OX CUP */
    { 0, 0, 0 },    /* SEISMO SLIDE GALA */
    { 1927, 1810, 1693 },    /* BRANNOCK BIG 300 */
    { 2256, 2108, 1960 },    /* RACEWAY COLOSSEUM */
    { 0, 0, 0 },    /* BOSS */
    { 529, 500, 471 },    /* COBBLE DASH */
    { 860, 810, 760 },    /* LANTERN LAPS */
    { 0, 0, 0 },    /* VINE STREET SLIDE */
    { 588, 551, 515 },    /* FIRST SWITCHBACK */
    { 1304, 1208, 1112 },    /* WELL STREET LAPS */
    { 471, 439, 408 },    /* SHORELINE */
    { 1248, 1155, 1062 },    /* MILL LANE LAPS */
    { 0, 0, 0 },    /* SNAKE CHARMER */
    { 711, 662, 614 },    /* PINE BARREN BOLT */
    { 1240, 1147, 1054 },    /* SUMMIT RING */
    { 651, 606, 561 },    /* OVER THE TOP */
    { 1028, 946, 864 },    /* WOODS AND VALE */
    { 0, 0, 0 },    /* HAIRPIN HAIKU */
    { 697, 648, 599 },    /* CANYON FEVER */
    { 928, 857, 786 },    /* MOONLIGHT TOUR */
    { 420, 395, 371 },    /* SKYLINE PLUNGE */
    { 1369, 1276, 1184 },    /* CHAPEL BELLS */
    { 0, 0, 0 },    /* SERPENT KING */
    { 636, 597, 558 },    /* THE WHOLE HILL */
    { 1792, 1670, 1548 },    /* GRAND HILL TOUR */
    { 543, 516, 490 },    /* WINE TRUCK RUN */
    { 1345, 1252, 1159 },    /* LOW ROAD LAPS */
    { 0, 0, 0 },    /* BARREL ROLL */
    { 535, 508, 482 },    /* TIMBER TRAIL */
    { 1288, 1219, 1150 },    /* MILLSTONE LAPS */
    { 492, 459, 427 },    /* BRAKE CHECK */
    { 1180, 1087, 995 },    /* LUMBER LAPS */
    { 0, 0, 0 },    /* LOOSE GRAVEL */
    { 552, 511, 470 },    /* LOW GEAR */
    { 1297, 1201, 1105 },    /* RIDGE RUNNERS */
    { 451, 424, 397 },    /* ROCKSLIDE */
    { 1173, 1096, 1020 },    /* QUIET VILLAGE */
    { 0, 0, 0 },    /* HEAVY SNAKE */
    { 669, 629, 589 },    /* SKY HAULER */
    { 958, 893, 828 },    /* TOUR DE FORCE */
    { 665, 625, 586 },    /* LANDSLIDE */
    { 1571, 1457, 1343 },    /* THUNDER VALE */
    { 0, 0, 0 },    /* TITAN TANGO */
    { 722, 674, 626 },    /* SUMMIT OR NOTHING */
    { 950, 886, 822 },    /* HILL COLOSSEUM */
    { 440, 406, 372 },    /* FIRST EXIT */
    { 1176, 1083, 991 },    /* RING ROAD ROOKIES */
    { 475, 439, 403 },    /* BAY BREEZE */
    { 699, 645, 592 },    /* COMMUTER CUP */
    { 1188, 1089, 990 },    /* ONCE AROUND */
    { 396, 367, 339 },    /* HARBOUR LIGHTS */
    { 987, 914, 842 },    /* FIVE K */
    { 594, 552, 510 },    /* NO SHOULDER */
    { 509, 472, 435 },    /* WESTERN CURVES */
    { 1932, 1791, 1650 },    /* LOOP THE LOOP */
    { 331, 306, 282 },    /* TUNNEL VISION */
    { 891, 825, 759 },    /* CITY IN THE MIRROR */
    { 566, 525, 484 },    /* LAST CALL FOR BOARDING */
    { 454, 421, 388 },    /* NORTHERN LIGHTS */
    { 1740, 1612, 1484 },    /* ORBIT */
    { 346, 324, 303 },    /* SOUND BARRIER */
    { 1712, 1590, 1468 },    /* THREE HUNDRED CLUB */
    { 554, 517, 480 },    /* RED EYE EXPRESS */
    { 758, 708, 658 },    /* MIDNIGHT TO DAWN */
    { 1712, 1588, 1465 },    /* THE BIG LOOP */
    { 479, 445, 412 },    /* WIDE LOAD */
    { 1180, 1099, 1018 },    /* TOLL ROAD */
    { 444, 413, 382 },    /* EIGHTEEN GEARS */
    { 752, 701, 651 },    /* AIR FREIGHT */
    { 1175, 1096, 1018 },    /* MILES AND MILES */
    { 388, 357, 327 },    /* CONVOY */
    { 1042, 959, 877 },    /* TRUCK STOP TROPHY */
    { 543, 496, 450 },    /* OVERSIZE */
    { 896, 831, 767 },    /* LONG HAUL */
    { 2035, 1877, 1719 },    /* RING OF DIESEL */
    { 367, 343, 319 },    /* STEEL TIDE */
    { 913, 849, 786 },    /* HEAVY ORBIT */
    { 584, 544, 504 },    /* CARGO HOLD */
    { 553, 516, 480 },    /* JACKKNIFE */
    { 1795, 1669, 1543 },    /* GRAVITY WELL */
    { 470, 434, 398 },    /* BATTERING RAM */
    { 1782, 1652, 1522 },    /* THE GREAT WHEEL */
    { 575, 536, 498 },    /* RUNWAY GIANTS */
    { 786, 736, 686 },    /* LEVIATHAN ROAD */
    { 1784, 1656, 1528 },    /* END OF THE ROAD */
    { 146, 132, 118 },    /* WHEELS UP */
    { 1517, 1403, 1289 },    /* STUDENT PILOT 500 */
    { 0, 0, 0 },    /* CLEARED FOR TAKEOFF */
    { 1342, 1243, 1144 },    /* HOLDING PATTERN */
    { 235, 213, 191 },    /* HALF MILE HIGH */
    { 126, 113, 101 },    /* STANDBY PASSENGERS */
    { 1297, 1206, 1116 },    /* LEFT TURN CLUB */
    { 0, 0, 0 },    /* FLIGHT LEVEL ONE */
    { 1198, 1108, 1019 },    /* INFIELD OF DREAMS */
    { 199, 180, 161 },    /* TAILWIND */
    { 111, 101, 92 },    /* FIRST CLASS */
    { 1555, 1440, 1326 },    /* FULL THROTTLE 500 */
    { 0, 0, 0 },    /* JET LAG */
    { 969, 896, 824 },    /* FINAL APPROACH */
    { 173, 159, 145 },    /* HEADWIND */
    { 104, 97, 91 },    /* SUPERSONIC */
    { 1896, 1764, 1633 },    /* THE STREET RACER 500 */
    { 0, 0, 0 },    /* MACH ONE */
    { 973, 916, 860 },    /* GRAND DEPARTURE */
    { 163, 153, 144 },    /* AFTERBURNER */
    { 150, 136, 122 },    /* EXCESS BAGGAGE */
    { 1510, 1419, 1329 },    /* TUG OF WAR 500 */
    { 0, 0, 0 },    /* GROUND CREW */
    { 1380, 1281, 1183 },    /* BAGGAGE CLAIM */
    { 241, 218, 195 },    /* HEAVY LIFT */
    { 139, 124, 109 },    /* CARGO DOOR */
    { 1353, 1256, 1160 },    /* FUEL TRUCK 500 */
    { 0, 0, 0 },    /* LONG RUNWAY */
    { 1256, 1160, 1065 },    /* LAYOVER */
    { 213, 192, 172 },    /* BLACK BOX */
    { 113, 103, 94 },    /* JUMBO */
    { 1600, 1493, 1387 },    /* THUNDERBOWL 500 */
    { 0, 0, 0 },    /* WIDE BODY */
    { 1001, 929, 857 },    /* FENCE TO FENCE */
    { 177, 163, 149 },    /* FOUR ENGINES */
    { 112, 102, 92 },    /* TERMINAL VELOCITY */
    { 1964, 1834, 1705 },    /* THE HEAVY 500 */
    { 0, 0, 0 },    /* TOUCHDOWN */
    { 1031, 963, 895 },    /* WORLD TOUR */
    { 174, 159, 145 },    /* LAST DEPARTURE */
    { 523, 493, 464 },    /* MILLBROOK DAIRY DASH */
    { 930, 877, 824 },    /* OLD TOWN BAKERY CUP */
    { 0, 0, 0 },    /* LEMONCELLO SLIDE */
    { 925, 872, 819 },    /* COPPER KETTLE TROPHY */
    { 479, 446, 414 },    /* PINECONE OUTFITTERS RUN */
    { 1158, 1071, 984 },    /* LANTERN FESTIVAL CUP */
    { 0, 0, 0 },    /* VINTNER'S DRIFT */
    { 1125, 1037, 949 },    /* CLOUDBERRY CLASSIC */
    { 648, 603, 559 },    /* ALPENGLOW SPRINT */
    { 1500, 1389, 1278 },    /* STRAUBEN HILL TROPHY */
    { 0, 0, 0 },    /* SAFFRON SMOKE NIGHT */
    { 1526, 1404, 1283 },    /* GOLDEN GOAT CUP */
    { 636, 597, 558 },    /* OBSERVATORY PRIZE */
    { 1838, 1718, 1599 },    /* GRAND CRU MASTERS */
    { 0, 0, 0 },    /* VELVET VINE GALA */
    { 1792, 1670, 1548 },    /* GALLUCCI HILL CLASSIC */
    { 607, 572, 537 },    /* HAYBALE HUSTLE */
    { 958, 907, 857 },    /* TRACTOR SUPPLY CUP */
    { 0, 0, 0 },    /* MUDDY BOOTS SLIDE */
    { 955, 904, 854 },    /* GRANDPA'S CIDER 100 */
    { 499, 465, 432 },    /* SAWMILL SCRAMBLE */
    { 1307, 1208, 1109 },    /* QUARRY STONE CUP */
    { 0, 0, 0 },    /* BOULDER BEER DRIFT */
    { 1201, 1116, 1031 },    /* ORYX MOUNTAIN TROPHY */
    { 672, 632, 592 },    /* AVALANCHE RESCUE RUN */
    { 1060, 985, 911 },    /* BLACKSMITH CUP */
    { 0, 0, 0 },    /* BIG BARREL BURNOUT */
    { 1548, 1447, 1347 },    /* SUMMIT STEEL TROPHY */
    { 662, 623, 584 },    /* MOUNTAIN KING PRIZE */
    { 1910, 1789, 1668 },    /* IRON VINEYARD CUP */
    { 0, 0, 0 },    /* THUNDERHEAD GALA */
    { 1878, 1752, 1626 },    /* BRANNOCK HILL GIANT */
    { 1517, 1403, 1289 },    /* SKYBITE SNACKS 400 */
    { 1343, 1260, 1178 },    /* LOST LUGGAGE LAPS */
    { 613, 569, 525 },    /* DUTY FREE DASH */
    { 1342, 1243, 1144 },    /* WINDSOCK TROPHY */
    { 1715, 1595, 1475 },    /* JETSTREAM COLA 500 */
    { 1708, 1583, 1459 },    /* AISLE SEAT CUP */
    { 472, 439, 406 },    /* WINDOW SEAT SPRINT */
    { 1080, 1002, 924 },    /* KAZE AVIATION TROPHY */
    { 1932, 1789, 1647 },    /* ZENKA SPEED WEEK */
    { 1616, 1498, 1380 },    /* SONIC LOUNGE CUP */
    { 471, 437, 404 },    /* RED EYE COFFEE RUN */
    { 1892, 1749, 1607 },    /* HALCYON ENDURANCE */
    { 1977, 1840, 1703 },    /* NITRONIX 600 */
    { 1955, 1841, 1728 },    /* PLATINUM WINGS CUP */
    { 410, 385, 361 },    /* PRIVATE JET SPRINT */
    { 1920, 1806, 1692 },    /* WORLD TERMINAL GRAND PRIX */
    { 1510, 1419, 1329 },    /* FORKLIFT KINGS 300 */
    { 1380, 1281, 1183 },    /* CARGO CULT CUP */
    { 565, 526, 487 },    /* CATERING VAN SPRINT */
    { 1382, 1302, 1223 },    /* DE-ICER TROPHY */
    { 1787, 1659, 1532 },    /* OKTANIA TANKER 400 */
    { 1256, 1160, 1065 },    /* RUNWAY SWEEPERS CUP */
    { 551, 510, 470 },    /* TOW BAR SPRINT */
    { 1142, 1050, 959 },    /* HOSHU LOGISTICS TROPHY */
    { 1988, 1855, 1723 },    /* MAMMOTH AIR 500 */
    { 1591, 1484, 1377 },    /* HANGAR DOORS CUP */
    { 439, 409, 379 },    /* FIRE TRUCK SPRINT */
    { 1954, 1812, 1670 },    /* NORDEN FREIGHT TROPHY */
    { 2047, 1912, 1777 },    /* IRONSIDE 600 */
    { 2185, 2045, 1906 },    /* HEAVY WEATHER CUP */
    { 481, 448, 415 },    /* MAXIMUM TAKEOFF WEIGHT */
    { 2027, 1894, 1761 },    /* AIRPORT COLOSSUS */
    { 0, 0, 0 },    /* CAUGHT ON CAMERA */
    { 0, 0, 0 },    /* SMILE FOR THE FLASH */
    { 0, 0, 0 },    /* NO SPEED LIMIT */
    { 0, 0, 0 },    /* OFF THE CLOCK */
    { 0, 0, 0 },    /* OVER THE LIMIT */
    { 0, 0, 0 },    /* RUNAWAY TRUCK */
    { 0, 0, 0 },    /* BRAKES ARE OPTIONAL */
    { 0, 0, 0 },    /* MASS TIMES VELOCITY */
    { 722, 683, 644 },    /* MUDHOUND PUPPY CUP */
    { 1400, 1324, 1249 },    /* GRITTY'S GRANOLA CUP */
    { 806, 762, 719 },    /* TIMBERLINE TENTS STAGE */
    { 1759, 1660, 1561 },    /* MUDHOUND ROOKIE TROPHY */
    { 770, 719, 669 },    /* LUGNUT TIRES STAGE */
    { 1591, 1475, 1360 },    /* PINE TAR SOAP CUP */
    { 1574, 1456, 1338 },    /* ROOSTERTAIL RADIO CUP */
    { 1719, 1593, 1467 },    /* MUDHOUND TROPHY */
    { 1701, 1587, 1474 },    /* FLAP AND SKID CUP */
    { 666, 622, 578 },    /* HIGH BANK LUMBER STAGE */
    { 1458, 1354, 1250 },    /* DUSTDEVIL FILTERS CUP */
    { 1729, 1611, 1494 },    /* MUDHOUND MASTERS */
    { 689, 649, 609 },    /* SIDEWAYS SPRINGS STAGE */
    { 2080, 1948, 1816 },    /* GRAVEL PIT GRAND PRIX */
    { 2291, 2140, 1990 },    /* MIDNIGHT PINES CUP */
    { 1590, 1484, 1378 },    /* MUDHOUND WORLD FINAL */
    { 739, 702, 665 },    /* MUDHOUND BIG PUP CUP */
    { 1438, 1366, 1294 },    /* STUMP PULLER CUP */
    { 826, 785, 745 },    /* PORTABLE SAWMILL STAGE */
    { 1788, 1698, 1608 },    /* MUDHOUND HAULERS TROPHY */
    { 806, 752, 699 },    /* TOW STRAP STAGE */
    { 1646, 1522, 1399 },    /* BEDROCK LINERS CUP */
    { 1655, 1538, 1422 },    /* CAMP STOVE CHILI CUP */
    { 1657, 1543, 1429 },    /* MUDHOUND TITAN TROPHY */
    { 1776, 1669, 1562 },    /* LOGJAM LAGER CUP */
    { 687, 641, 596 },    /* LOW RANGE GEAR STAGE */
    { 1614, 1512, 1411 },    /* DIGGER RENTALS CUP */
    { 1665, 1562, 1460 },    /* MUDHOUND MAMMOTHS */
    { 721, 679, 637 },    /* LANDSLIDE LIFTS STAGE */
    { 2165, 2028, 1891 },    /* IRON SHOVEL GRAND PRIX */
    { 2217, 2081, 1945 },    /* MONSTER MUD CUP */
    { 1763, 1655, 1547 },    /* MUDHOUND TOP DOG */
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
