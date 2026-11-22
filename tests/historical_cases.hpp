#pragma once
struct HistoricalCase {
    const char *country,*name; double l,b,t,scale,tons,kg_per_ton,speed;
    const char *length_basis,*condition,*power,*source; bool available;
};
inline constexpr double lt=1016.0469088;
inline constexpr HistoricalCase historical_cases[]={
 {"US","BB Iowa BB-4",360,72+2.0/12,24,.3048,11346,lt,17.09,"unspecified proxy","load unknown; long-ton assumption","unknown","https://www.history.navy.mil/research/histories/ship-histories/danfs/i/iowa-ii.html",true},
 {"GB","BC Hood",873,105,32.5,.3048,44600,lt,32,"unspecified proxy","load unknown; long-ton assumption","unknown","https://www.hmshood.org.uk/ship/pamphlet30s.htm",true},
 {"US","CA Baltimore",673+5.0/12,70+10.0/12,20.5,.3048,13600,lt,33,"unspecified proxy","mean draft; load unknown; long-ton assumption","unknown","https://www.history.navy.mil/research/histories/ship-histories/danfs/b/baltimore-v.html",false},
 {"US","CL Cleveland",610+1.0/12,66.5,20,.3048,10000,lt,33,"unspecified proxy","load unknown; long-ton assumption","unknown","https://www.history.navy.mil/research/histories/ship-histories/danfs/c/cleveland-ii.html",true},
 {"US","DD Fletcher",376.25,39+8.0/12,13,.3048,2100,lt,36,"unspecified proxy","load unknown; long-ton assumption","unknown","https://www.history.navy.mil/research/histories/ship-histories/danfs/f/fletcher.html",false},
 {"DE","BB Bismarck standard",241.5,36,8.7,1,42321,1000,29,"LWL","standard displacement + standard draft","136000 shp normal maximum; trial load unknown","https://www.navweaps.com/index_inro/INRO_Bismarck.php Table I",true},
 {"DE","BB Bismarck design",241.5,36,9.3,1,45928,1000,29,"LWL","design displacement + design draft","136000 shp normal maximum; trial load unknown","https://www.navweaps.com/index_inro/INRO_Bismarck.php Table I",true},
 {"DE","BB Bismarck full load",241.5,36,9.99,1,49924,1000,29,"LWL","full load displacement + full load draft","136000 shp normal maximum; trial load unknown","https://www.navweaps.com/index_inro/INRO_Bismarck.php Table I",true},
 {"IT","BB Vittorio Veneto",237.8,32.9,10.5,1,45963,1000,30,"LOA proxy; LPP=224.5m","full load displacement; draft load unknown","140000 HP; convention and basis unknown","https://www.marina.difesa.it/noi-siamo-la-marina/pilastro-operativo/mezzi/mezzi-storici/Pagine/TUVZ/veneto_battaglia.aspx",true},
 {"IT","CA Zara",182.8,20.6,7.2,1,14530,1000,32,"LOA proxy; LPP=180m","full load displacement; draft load unknown","95000 HP; convention and basis unknown","https://www.marina.difesa.it/noi-siamo-la-marina/pilastro-operativo/mezzi/mezzi-storici/Pagine/TUVZ/zara.aspx",true},
 {"JP","BB Yamato",263,38.9,10.4,1,69100,1000,27.3,"LOA proxy; maximum beam","mean draft; load unknown; metric-ton assumption","15000 馬力 as printed; unresolved, excluded","https://jmapps.ne.jp/maritime_science/det.html?data_id=11760",true},
 {"FR","BB Richelieu",244,33.1,9.6,1,48500,1000,30,"unspecified proxy","full load French edition; draft load unknown","155000 chevaux; basis unknown","https://boutique.aamm.fr/plan-cuirasse-richelieu (French edition)",true}
};
