# 六国历史舰船对照

资料日期：2026-11-01。数据位于 `tests/historical_cases.hpp`，由 `naval_historical` 使用同一计算流程执行。覆盖美国、英国、德国、意大利、日本、法国，共 10 艘舰、12 个状态，包含 BB、BC、CA、CL、DD。

## 统一口径

- 计算单位：m、kg、kn、kW。原始英尺与吨数保留；英尺乘 0.3048，长吨乘 1016.0469088，公吨乘 1000。
- 长度分别标记 LWL、LOA 或未说明；LPP 另列。没有水线长的案例使用来源长度作为概念模型长度，并明确标为代理，不按固定比例猜测 LWL。
- 排水量分别标记标准、设计、满载、未知；吃水另记对应状态。不把标准排水量统一改叫满载，也不合并不同状态求平均。
- 比较功率必须同时具备明确的单位、轴/指示/制动类型，以及同一装载下的航速。机械 hp/shp 与公制 PS/CV/ch 分别使用 0.7456998715822702 和 0.73549875 kW；单位不明的 HP 和类型不明的 chevaux 保留原文，不参与误差统计。有效功率不直接与轴功率相除。
- 全部几何案例采用 rho=1025、Cm=0.98、艏艉段比例各 0.4、无艉板、型深=1.6T、KG=T、LCG=生成船体 LCB。它们是统一的概念船体假设。未启用阻力外推。

## 输入与结果

质量栏单位为公吨，带 * 表示来源未明确吨制、采用注明的换算假设。长度、宽度、吃水为 m。功率是概念船体有效功率。

| 国别 / 舰船 | L / B / T | 排水量 t | 工况 | 航速 kn | 有效功率 kW |
|---|---|---:|---|---:|---:|
| US BB Iowa BB-4 | 109.728 / 21.9964 / 7.3152 | 11528.07* | 未说明 | 17.09 | 4200.53 |
| GB BC Hood | 266.0904 / 32.004 / 9.906 | 45315.69* | 未说明 | 32 | 54674.41 |
| US CA Baltimore | 205.257 / 21.59 / 6.2484 | 13818.24* | 未说明；平均吃水 | 33 | 不可用：L/B>9.5 |
| US CL Cleveland | 185.9534 / 20.2692 / 6.096 | 10160.47* | 未说明 | 33 | 26873.88 |
| US DD Fletcher | 114.681 / 12.0904 / 3.9624 | 2133.70* | 未说明 | 36 | 不可用：Fn、Cp 超范围 |
| DE BB Bismarck | 241.5 / 36 / 8.70 | 42321 | 标准排水量、标准吃水 | 29 | 40310.25 |
| DE BB Bismarck | 241.5 / 36 / 9.30 | 45928 | 设计排水量、设计吃水 | 29 | 42637.56 |
| DE BB Bismarck | 241.5 / 36 / 9.99 | 49924 | 满载排水量、满载吃水 | 29 | 45234.55 |
| IT BB Vittorio Veneto | 237.8 / 32.9 / 10.5 | 45963 | 满载；吃水状态未说明 | 30 | 47667.25 |
| IT CA Zara | 182.8 / 20.6 / 7.2 | 14530 | 满载；吃水状态未说明 | 32 | 34809.14 |
| JP BB Yamato | 263 / 38.9 / 10.4 | 69100* | 未说明；平均吃水 | 27.3 | 53254.16 |
| FR BB Richelieu | 244 / 33.1 / 9.6 | 48500 | 满载；吃水状态未说明 | 30 | 51992.60 |

12 个状态均通过几何一致性与模型适用范围测试：吃水误差限 1e-8 m，质量残差限 0.01 kg。CA Baltimore 和 DD Fletcher 的通过条件是报告阻力不可用。执行结果保存于 `build/historical-multinational.log`。

## 来源

- 美国：[Iowa](https://www.history.navy.mil/research/histories/ship-histories/danfs/i/iowa-ii.html)、[Baltimore](https://www.history.navy.mil/research/histories/ship-histories/danfs/b/baltimore-v.html)、[Cleveland](https://www.history.navy.mil/research/histories/ship-histories/danfs/c/cleveland-ii.html)、[Fletcher](https://www.history.navy.mil/research/histories/ship-histories/danfs/f/fletcher.html)，美国海军 NHHC / DANFS 官方舰史。
- 英国：[Hood 舰上参观册](https://www.hmshood.org.uk/ship/pamphlet30s.htm)，Hood Association 转录历史资料；长度定义、装载未说明。
- 德国：[Garzke 与 Dulin 的 Bismarck 研究，Table I](https://www.navweaps.com/index_inro/INRO_Bismarck.php)，采用表中明确标记 mt 的质量及公制尺寸，不混用表中经过取整的英制列。其 LWL=241.5 m、三个状态的排水量与吃水逐项配对。136000 shp 与 29 kn 属正常最大输出，但未确定对应上述哪一装载。
- 意大利：[Vittorio Veneto](https://www.marina.difesa.it/noi-siamo-la-marina/pilastro-operativo/mezzi/mezzi-storici/Pagine/TUVZ/veneto_battaglia.aspx)、[Zara](https://www.marina.difesa.it/noi-siamo-la-marina/pilastro-operativo/mezzi/mezzi-storici/Pagine/TUVZ/zara.aspx)，意大利海军官方舰史。LPP 分别为 224.5 m、180 m；本表使用明确标注 f.t. 的 LOA。
- 日本：[船の科学館馆藏说明，资料 19840336B](https://jmapps.ne.jp/maritime_science/det.html?data_id=11760)，采用该馆公布的全长、最大宽、平均吃水与最大航速。
- 法国：[AAMM Richelieu 1946 舰船图纸专著说明](https://boutique.aamm.fr/plan-cuirasse-richelieu)，采用法文版本的 48500 t 满载、244 m、33.10 m、9.60 m、30 kn。AAMM 为海事博物馆之友协会，不是海军试航档案。

## 已知问题

所有案例当前均不具备完整的同工况性能验证资料，因此性能误差合格样本数为 0。统一的是字段定义和计算条件，不能据此声称历史装载条件已经全部统一。构造 Cb 使用了目标排水量，吃水符合输入只证明几何一致性；真实船型、推进效率和附体尚未取得。

Richelieu 的 AAMM 法文页写满载 48500 t，英文页写 48000 t；本组采用法文值并保留语言版本。大和馆藏页写 15000 馬力，功率数值待核实且类型未说明，未用于比较。意大利官网 HP 未区分机械马力、公制马力及轴功率，未换算成比较基准。美英页面的 tons 按长吨解释，大和的排水トン按公吨解释，均保留假设标记。

Liberty 和 Dreadnought 的旧量级对照没有同工况依据，当前统一测试集不采用其 0.6—1.4 功率比带作为合格条件。其他历史验证文档中的旧结果属于各自注明日期的记录。
