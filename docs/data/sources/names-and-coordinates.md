# Sources for the names and the coordinates of the places of Italy and Austria

Research only. Nothing in `data/` or in the code was changed by this report. Every number below was computed on 2026-11-20 from files downloaded that day into a temporary folder outside the repository, by joining them to the nodes of `data/tree`. No count is quoted from memory or from a web page.

The nodes of the tree today:

| Country | Level | Nodes |
| ------- | ----- | ----: |
| Italy | regione | 1 |
| Italy | provincia | 8 |
| Italy | comune | 9 |
| Austria | bundesland | 9 |
| Austria | bezirk | 93 |
| Austria | gemeinde | 2091 |
| Austria | gemeindebezirk (districts of Vienna) | 23 |

The country nodes (italy, austria) are not in this report: they have no name in any source we use, and a country has no single point.

## 1. The choice: one source per level

| Country | Level | Names | Coordinates |
| ------- | ----- | ----- | ----------- |
| Italy | regione | ISTAT, Elenco dei comuni italiani | ISTAT, Confini delle unita amministrative (Reg layer) |
| Italy | provincia | ISTAT, Elenco dei comuni italiani | ISTAT, Confini delle unita amministrative (ProvCM layer) |
| Italy | comune | ISTAT, Elenco dei comuni italiani | ISTAT, Confini delle unita amministrative (Com layer) |
| Austria | bundesland | Statistik Austria, classification file of OGD_f0743_VZ_HIS_GEM_4 | Statistik Austria, OGDEXT_NUTS_1 (NUTS2 layer) |
| Austria | bezirk | Statistik Austria, classification file of OGD_f0743_VZ_HIS_GEM_4 | Statistik Austria, OGDEXT_POLBEZ_1 |
| Austria | gemeinde | Statistik Austria, classification file of OGD_bevstandjbab2002_BevStand_2026 | Statistik Austria, OGDEXT_GEM_MP_1 (points) |
| Austria | gemeindebezirk | Statistik Austria, classification file of OGD_bevstandjbab2002_BevStand_2026 | Statistik Austria, OGDEXT_GEM_MP_1 (points) |

All seven levels are covered by the two national statistical offices, which are already the sources of our codes and names, so the hierarchy, the codes, the names and the coordinates stay inside one source per country.

**Second choice, for names in other languages:** Wikidata (CC0). The national sources give the name in the national language only (plus English for the Austrian upper levels). Wikidata matches almost every node and carries German, English and Italian labels, but it is edited continuously and has no dated edition. If several languages are wanted, Wikidata is the only reviewed source that provides them at every level.

## 2. The sources that were measured

Every source below was downloaded and joined to our nodes. "Matches" counts our nodes that the source contains, by the join described in the row.

### 2.1 ISTAT, Elenco dei comuni italiani (names, Italy)

- File: https://www.istat.it/storage/codici-unita-amministrative/Elenco-comuni-italiani.csv, already kept in `data/sources/istat/`. CSV, Latin-1, 7896 comuni rows, file dated 2024-01-26.
- **Licence: CC BY 4.0.** Confirmed on https://www.istat.it/note-legali/, which states "Creative Commons - Attribuzione - versione 4.0" for the contents of the site. Open, attribution only, not copyleft.
- **Languages of the names:** Italian for every row ("Denominazione in italiano"). A second official name exists for 124 of 7896 comuni ("Denominazione altra lingua": German in Suedtirol, French in Valle d'Aosta, Slovene, Ladin, Sardinian). No English, no other language.
- **Coordinates: none.** This file has codes and names only.
- **Matches:** regione 1/1, provincia 8/8, comune 9/9. The join is by code: Codice Regione, Codice dell'Unita territoriale sovracomunale, Codice Comune formato alfanumerico, which are the codes already in our metadata files.

### 2.2 ISTAT, Confini delle unita amministrative a fini statistici (coordinates, Italy)

- File: https://www.istat.it/storage/cartografia/confini_amministrativi/generalizzati/2024/Limiti01012024_g.zip, 11.9 MB, edition 2024-01-01, three layers used: Com (7899 rows), ProvCM (107), Reg (20).
- **Licence: CC BY 4.0**, from the same ISTAT note legali as above. I could not open the dataset's own page (it answers 301 to the address I tried), so the licence is the general one of the ISTAT site, not a statement printed on the download page.
- **Languages of the names:** Italian (COMUNE, DEN_UTS, DEN_REG), same as 2.1.
- **Kind of coordinates: boundaries, not points.** Polygons in WGS 84 / UTM zone 32N (from the .prj of the layers), generalised for statistical use. A point for a place has to be computed from the polygon, for example its centroid, which is not always inside the shape for a coastal or horseshoe-shaped comune.
- **Matches:** comune 9/9 by PRO_COM_T, provincia 8/8 by COD_UTS, regione 1/1 by COD_REG.

### 2.3 Statistik Austria, classification files (names, Austria)

- Files: the two already kept in `data/sources/statistik-austria/` (OGD_f0743_VZ_HIS_GEM_4 for bundeslaender and bezirke, OGD_bevstandjbab2002_BevStand_2026 for gemeinden and the districts of Vienna).
- **Licence: CC BY 4.0** ("Creative Commons Namensnennung 4.0 International" on the dataset pages of data.statistik.gv.at). Attribution: "Datenquelle: Statistik Austria - data.statistik.gv.at".
- **Languages of the names:** German for every row. English for the upper file: 105 of 105 rows have an `en_name` (for example "Carinthia", "Eisenstadt urban area"). The municipality file has an `en_name` column, but it is empty in all 2116 rows.
- **Coordinates: none.**
- **Matches:** bundesland 9/9, bezirk 93/93, gemeinde 2091/2091, gemeindebezirk 23/23. These are the files our names and codes already come from, so the match is exact by construction.

### 2.4 Statistik Austria, geodata (coordinates, Austria)

Three datasets of the same portal, all **CC BY 4.0**, all with names in German only (`g_name`) and the attribute `g_id` that is the code we already store:

| Dataset | Downloaded | Kind of coordinates | Matches |
| ------- | ---------- | ------------------- | ------- |
| OGDEXT_GEM_MP_1, Gemeinden Mittelpunkte 2026-01-01 | 63 KB, 2114 points | **points**, the "Bevoelkerungsschwerpunkt" (population-weighted centre) of each gemeinde, projection MGI / Austria Lambert, EPSG 31287 | gemeinde 2091/2091, gemeindebezirk 23/23 by `g_id` |
| OGDEXT_POLBEZ_1, Politische Bezirke 2026-01-01 | 8.3 MB, 117 polygons | **boundaries**, same projection | bezirk 93/93 by `g_id` |
| OGDEXT_NUTS_1, NUTS2 2021-01-01 | 3.6 MB, 9 polygons | **boundaries**, same projection | bundesland 9/9, joined on the NUTS code already in our metadata (AT11 .. AT34) |
| OGDEXT_GEM_1, Gemeinden 2026-01-01 | 26.6 MB, 2114 polygons | **boundaries**, same projection | gemeinde 2091/2091, gemeindebezirk 23/23 by `g_id` (an alternative to the points above) |

The download link on the dataset pages is a WFS call on www.statistik.gv.at that returns a zipped shapefile; it redirects, so a client has to follow redirects. The projection is not WGS 84: using these coordinates means reprojecting from EPSG 31287, which this report did not do.

### 2.5 GeoNames, country dumps (names and coordinates, both countries)

- Files: https://download.geonames.org/export/dump/AT.zip and IT.zip, downloaded 2026-11-20 (the dumps are rebuilt daily), plus alternateNamesV2.zip (205 MB) for the language tags.
- **Licence: CC BY 4.0**, stated in the readme.txt inside each archive. Attribution: GeoNames.
- **Languages of the names:** the main name is the local official one (German for Austria, Italian for Italy). Names in other languages are in a separate file with language tags. Over the 2234 of our places that GeoNames matches, that file holds 164 distinct language tags, but the coverage is thin: a German-tagged name for 113 places, English for 68, Italian for 57, French for 39, Slovene 27, Hungarian 29, Croatian 22. Most entries of the alternate-name file are not languages at all but link and short-name markers.
- **Kind of coordinates: one point per place**, WGS 84, five decimals. GeoNames does not document how the point is placed inside the unit; for an administrative unit it is usually the seat or the centre of the main settlement.
- **Matches:** regione 1/1 (by name), provincia 8/8 (by the car plate in admin2, through the ISTAT plate column), comune 9/9 (admin3 is the ISTAT code), bundesland 9/9 (admin1 01..09), bezirk 93/93 (admin2 is the Bezirk code), gemeinde 2091/2091 (admin3 is the Gemeindekennziffer), gemeindebezirk 23/23 but **not by code**: GeoNames writes the Vienna districts with the three-digit Gemeindebezirk number (901 .. 923), so they match only by the district name, the same join our postal loader already uses.

### 2.6 Wikidata (names in several languages and coordinates, both countries)

- Queried live at https://query.wikidata.org/sparql on 2026-11-20. Joins: Italy by P635 (ISTAT ID), Austrian gemeinden and districts of Vienna by P964 (Austrian municipality key), bundeslaender by P300 (ISO 3166-2), bezirke through P1566 (GeoNames ID), because Wikidata has no property for the Bezirk code.
- **Licence: CC0 1.0** for all structured data, confirmed on https://www.wikidata.org/wiki/Wikidata:Licensing. Public domain, no attribution required, not copyleft. (The text of articles in other namespaces is CC BY-SA, which we do not use.)
- **Languages of the names:** labels in many languages per item. Measured on our nodes: Austrian gemeinden 2089 German, 2078 English, 2011 Italian labels of 2091; bezirke 91 German, 90 English, 89 Italian of the 91 items found; all 23 districts of Vienna and all 9 bundeslaender have the three; all 18 Italian nodes have the three.
- **Kind of coordinates: one point per item** (P625), WGS 84, in degrees. The meaning of the point is not fixed: for a municipality it is often the town hall or the centre of the main settlement, for a province sometimes the capital city.
- **Matches:** regione 1/1, provincia 8/8, comune 9/9, bundesland 9/9, gemeinde 2091/2091 (all with a coordinate), gemeindebezirk 23/23, bezirk **91/93**. The two missing are Linz (Stadt) and Waidhofen an der Ybbs (Stadt): no item of class "Bezirk in Austria" carries the GeoNames id of these two statutory-city districts, so the join finds nothing. They would need another join (by name) to be matched.

## 3. Sources rejected, and why

| Source | Why rejected |
| ------ | ------------ |
| OpenStreetMap, and anything derived from it (Nominatim, Overpass, Geofabrik extracts) | ODbL: copyleft, a share-alike database licence. Excluded by your rule. |
| Wikipedia pages and their infoboxes, and the ISO 3166-2 lists on Wikipedia | CC BY-SA 4.0: copyleft. |
| Eurostat GISCO, NUTS and LAU boundary files | The files carry "(C) EuroGeographics for the administrative boundaries", a restricted licence for the underlying boundaries, not an open one. |
| ISO 3166 Online Browsing Platform | ISO copyright, no open licence. |
| Oesterreichische Post, Postlexikon | The download page carries the company terms of use and no licence statement. No clear licence means no use. |
| Google, HERE, Mapbox geocoders | Commercial terms, no reuse of the data. |
| basemap.at, BEV address and boundary data | Not examined. They may well be open (CC BY 4.0), but I did not download or measure them, so they are outside this report rather than rejected on their licence. |

## 4. Where the sources disagree

Measured, not guessed:

- **Points differ by about a kilometre.** For the 2100 places where GeoNames and Wikidata both have a point (2091 Austrian gemeinden and 9 Italian comuni), the median distance between the two points is 1.05 km, the 90th percentile 3.13 km, the maximum 13.1 km (Vomp, Tirol). 495 places differ by more than 2 km, 59 by more than 5 km. The large ones are alpine municipalities whose territory is long: one source points at the village, the other at the middle of the area. This is the main reason to take the points from one source only.
- **Points and boundaries answer different questions.** The Statistik Austria points are the population-weighted centre; a centroid computed from the ISTAT or Statistik Austria polygons is the geometric centre. For a mountain or coastal unit the two can be kilometres apart, and a polygon centroid can fall outside its own unit. I did not compute the distance between them, because the Austrian files are in EPSG 31287 and reprojecting was out of scope.
- **Names: abbreviation of "Sankt".** For 22 of 2091 Austrian gemeinden the German Wikidata label differs from the Statistik Austria name, almost always "St." against "Sankt" (St. Kanzian am Klopeiner See against Sankt Kanzian am Klopeiner See), and in one case a longer official name (Dellach against Dellach im Gailtal). GeoNames agrees with Statistik Austria for all but one name (St. Stefan Afiesl against St. Stefan-Afiesl).
- **Names: Italian form of a comune.** For 1 of our 9 comuni the Italian Wikidata label differs from ISTAT: Reggio Emilia against the official Reggio nell'Emilia. GeoNames agrees with ISTAT for all 9.
- **Vienna.** GeoNames and the postal file identify a district of Vienna by the three-digit number 901 .. 923; Statistik Austria uses the five-digit Gemeindekennziffer 90101 .. 92301 that we store. Whoever joins the two has to translate, which is why only name-based joins were used for those nodes here.
- **Editions.** ISTAT boundaries are dated 2024-01-01 and the ISTAT name list 2024-01-26, while the Austrian files are the 2026 Gebietsstand. Italian data from 2024 can disagree with a newer Italian hierarchy; our Italian sample is small and the eight province and their capitals did not change between those dates.

## 5. What this report left out

- **Reprojection.** No Austrian coordinate was converted from EPSG 31287 to WGS 84, and no centroid was computed from any polygon. Both are needed before these sources can be used, and both can move a point.
- **BEV and basemap.at**, the Austrian mapping agency data, were not examined at all.
- **Addresses and house numbers**, population, altitude and time zones: the question was names and coordinates.
- **Non-administrative names** (Ortschaften, frazioni, localities): only the levels of our tree were measured.
- **The country nodes**, as said above.
- **A full check of GeoNames alternate names per level**: the language counts in 2.5 are over all 2234 matched places together, not per level.
- **Wikidata completeness over all Italy**: the P635 query over the whole country returned fewer rows than Wikidata reports having (4526 against 8061 items with that property), so the full-country figure is unreliable; the per-node lookups used for the counts here returned every node and are reliable.
- **No licence was accepted on trust**: where I could not open a page (the ISTAT cartography page), the report says so.

## 6. Choices I made

- **One statistical office per country,** rather than the source with the most languages. The hierarchy, the codes and the names already come from ISTAT and Statistik Austria, so a node keeps one origin, one edition date and one attribution line.
- **Points rather than boundaries for Austria,** because OGDEXT_GEM_MP_1 is small (63 KB for 2114 points), is published by the same office, and needs no geometry processing. For Italy there is no official point file in the sources examined, so the boundary layers are named, and a point has to be computed.
- **Wikidata named as the second choice for languages,** not as the first choice for anything, because it has no dated edition and its coordinates mean different things on different items.
- **"Matches" means joined by a code we already store**, except where the report says otherwise (the Italian regione by name, the Italian provincia through the car plate, the districts of Vienna by name, the Austrian bezirke in Wikidata through the GeoNames id).
- **The 23 districts of Vienna are counted as a level of their own,** as they are in the tree.
- **Generalised Italian boundaries** (the `_g` file, 11.9 MB) were downloaded instead of the full-resolution one, since only the attribute table and the projection were needed.

## 7. Files downloaded for this report

All into a temporary folder outside the repository, on 2026-11-20:

| File | Size | Served date |
| ---- | ---: | ----------- |
| geonames dump AT.zip | 1.6 MB | 2026-11-20 |
| geonames dump IT.zip | 4.4 MB | 2026-11-20 |
| geonames alternateNamesV2.zip | 205 MB | 2026-11-20 |
| ISTAT Limiti01012024_g.zip | 11.9 MB | edition 2024-01-01 |
| Statistik Austria GEM_MP 2026-01-01 (shapefile) | 63 KB | 2026 |
| Statistik Austria GEM 2026-01-01 (shapefile) | 26.6 MB | 2026 |
| Statistik Austria POLBEZ 2026-01-01 (shapefile) | 8.3 MB | 2026 |
| Statistik Austria NUTS2 2021-01-01 (shapefile) | 3.6 MB | 2021 |
| Wikidata SPARQL answers (several queries) | under 1 MB | queried live |

The ISTAT name list and the two Statistik Austria classification files were not downloaded again: the copies in `data/sources/` were used.
