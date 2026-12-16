#pragma once

// Facit för Lokal islast (planen 12.1 och 12.2). Facit A är arkets sparade rader ur
// ref/Linberäkning.xlsm, bladet Lokal islast, med full precision. Facit för läget Ny kommer ur en
// prototyp av planens modell (5.5) och är inget facit ur arket. Huvudet är fristående.
namespace kalkyl::localicecalc::facit {

// Linkraften i lastfall 11 och de andra talen ur linberäkningen för 241 mm² FeAl ATLE (planen 12.1).
inline constexpr double kH0 = 19000.004058867245;            // Y34, lastfall 11 i Ep
inline constexpr double kSigmaP0 = 78.83819111562933;
inline constexpr double kTransModulus = 90268.98645181344;   // E4
inline constexpr double kY29 = 21690.000000000633;           // lastfall 7 i Ei
inline constexpr double kW29 = 4.451792300599225;
inline constexpr double kZ29 = 253.57307514983125;
inline constexpr double kYMax = 39587.078641862885;          // stateTensionN(basis, 0, 31, Excel)

// En rad i arket (kolumn C-F) med de oavrundade talen. Texterna är det arket visar.
struct SheetRow {
    double spanM;
    const char* forceText;      // D
    const char* sagText;        // E
    const char* mallText;       // F
    double deltay0;             // F oavrundad
    double ymedel;              // H i isspannet
    double sagRaw;
    double mallRaw;
};

// Arkets 13 rader med G3-G9 = 3,6 / 50 / 165 / 225 / 5 / 20 / 11.
inline constexpr SheetRow kSheetRows[] = {
    {165, "213", "5,17", "759", 213.56873259475438, 20397.271327927985, 5.172107254147934, 759.9055653477221},
    {170, "234", "5,45", "755", 234.39062380937756, 20517.89871806273, 5.458039419085976, 755.4379818804122},
    {175, "256", "5,74", "750", 256.45032268855783, 20641.039178825275, 5.749316881377766, 750.9311845064836},
    {180, "279", "6,04", "746", 279.6718575482208, 20769.205780843433, 6.045007273017709, 746.2971941997172},
    {185, "304", "6,34", "741", 304.1486627555031, 20899.885453489405, 6.345579036551978, 741.6308589103845},
    {190, "329", "6,64", "736", 329.56599119110905, 21040.617408646598, 6.6484503416954635, 736.6703979717968},
    {195, "356", "6,95", "731", 356.32677820457565, 21181.349363803798, 6.956444203304482, 731.7758530760798},
    {200, "384", "7,26", "726", 384.2090555013077, 21327.107460216605, 7.267746003021536, 726.7746003021535},
    {205, "413", "7,58", "721", 413.18811406853774, 21477.891697885032, 7.582069846084373, 721.6723232441997},
    {210, "443", "7,89", "716", 443.23474451329895, 21633.702076809073, 7.8991334628384395, 716.474690506888},
    {215, "474", "8,21", "711", 474.31528531040453, 21794.53859698873, 8.218658734291747, 711.1873431512598},
    {220, "506", "8,54", "705", 506.5532588910846, 21957.888187796183, 8.541349623240958, 705.8966630777653},
    {225, "539", "8,86", "700", 539.764270070788, 22126.26391985926, 8.866018940681958, 700.5249533378337},
};

// En rad i läget Ny ur prototypen (planen 12.2).
struct NewRow {
    double spanM;
    double forceN;
    double sagM;
    double mall;
};

inline constexpr NewRow kNewRows[] = {
    {165, 213.513280, 5.171623, 759.834449}, {170, 234.404072, 5.458153, 755.453637},
    {175, 256.459322, 5.749390, 750.940717}, {180, 279.679575, 6.045068, 746.304652},
    {185, 304.062436, 6.344927, 741.554671}, {190, 329.602777, 6.648719, 736.700185},
    {195, 356.292950, 6.956205, 731.750698}, {200, 384.123022, 7.267157, 726.715728},
    {205, 413.080992, 7.581360, 721.604737}, {210, 443.153025, 7.898608, 716.427064},
    {215, 474.323665, 8.218711, 711.191863}, {220, 506.576053, 8.541488, 705.908058},
    {225, 539.892124, 8.866770, 700.584300},
};

// Linkraften H i isspannet i läget Ny och linkraften med fasta ändar (planen 12.2), inom 1e-3.
struct NewTension {
    double spanM;
    double tensionN;
    double fixedEndN;
};
inline constexpr NewTension kNewTensions[] = {
    {165, 20399.180390, 33687.099},
    {200, 21328.835199, 36050.141},
    {225, 22124.389613, 37529.226},
};

// Lastfall 11 med annan temperatur (planen 12.3, S5): H0 i läget Excel och Ny, och F, b och mall
// vid L 165, 200 och 225.
struct OtherTemp {
    double tempC;
    double h0Excel;
    double h0New;
    double excelForce[3];
    const char* excelSag[3];
    int excelMall[3];
    double newForce[3];
    double newSag[3];
    double newMall[3];
    double newTension[3];
};
inline constexpr OtherTemp kOtherTemps[] = {
    {100, 12605.750458566168, 12605.763414974399,
     {442, 761, 1038}, {"7,44", "10,25", "12,33"}, {1094, 1025, 974},
     {442.641243, 761.628139, 1038.770867}, {7.448930, 10.252000, 12.336359},
     {1094.424950, 1025.199952, 974.724646}, {14162.689, 15119.002, 15901.927}},
    {-40, 24406.08729025079, 24406.08729025079,
     {134, 247, 355}, {"4,11", "5,84", "7,19"}, {604, 584, 568},
     {134.393416, 247.916791, 355.192762}, {4.111532, 5.845286, 7.194332},
     {604.081810, 584.528602, 568.441047}, {25658.776, 26517.094, 27267.559}},
};

// Antal spann N vid L 200 (planen 12.3, S1): visat F i läget Excel och F i läget Ny.
struct SpanCountRow {
    int spanCount;
    int excelForce;
    double newForce;
};
inline constexpr SpanCountRow kSpanCounts[] = {
    {1, 0, 0.0},       {2, 0, 304.313},   {3, 229, 229.595},  {4, 229, 362.798},
    {5, 308, 308.423}, {10, 370, 404.668}, {11, 384, 384.123}, {12, 384, 407.621},
};

// Isspann längre än normalspannet (S2) med N 3: Excel visat F och Ny F.
struct LongSpanRow {
    double spanM;
    int excelForce;
    double newForce;
};
inline constexpr LongSpanRow kLongSpans[] = {
    {300, 506, 506.585}, {400, 802, 803.457}, {500, 1381, 1101.951}, {600, 3206, 1394.758},
};

// Kort kedja (S3) vid L 225 och N 11: längd, Excel F, om Excel varnar och Ny F.
struct ShortChainRow {
    double chainM;
    int excelForce;
    bool excelWarns;
    double newForce;
};
inline constexpr ShortChainRow kShortChains[] = {
    {1.0, 1704, false, 1705.034}, {0.5, 3115, false, 3115.100}, {0.2, 6963, false, 6963.185},
    {0.1, 11050, true, 11052.799}, {0.05, 14269, true, 14267.242}, {0.02, 16672, true, 16672.823},
};

}  // namespace kalkyl::localicecalc::facit
