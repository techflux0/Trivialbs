#!/usr/bin/env python3
"""Seed 300 HISTORY trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/history/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_history_quizzes.py --service service.json --dry-run
    python scripts/seed_history_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "history"
CATEGORY_NAME = "History"
SHUFFLE_SEED = 20241201

EASY: List[Tuple[str, str, List[str]]] = [
    ("Who was the first President of the United States?", "George Washington", ["John Adams", "Thomas Jefferson", "Benjamin Franklin"]),
    ("What year did World War II end?", "1945", ["1944", "1943", "1946"]),
    ("What year did World War II begin in Europe?", "1939", ["1937", "1941", "1938"]),
    ("What year did World War I begin?", "1914", ["1912", "1916", "1918"]),
    ("What year did World War I end?", "1918", ["1916", "1917", "1919"]),
    ("Who was the first human in space?", "Yuri Gagarin", ["Neil Armstrong", "Alan Shepard", "Buzz Aldrin"]),
    ("Who was the first man to walk on the Moon?", "Neil Armstrong", ["Buzz Aldrin", "Yuri Gagarin", "John Glenn"]),
    ("What year did humans first land on the Moon?", "1969", ["1967", "1971", "1965"]),
    ("What ship sank in 1912 after hitting an iceberg?", "Titanic", ["Lusitania", "Bismarck", "Olympic"]),
    ("What event caused the United States to enter World War II?", "Pearl Harbor", ["Lusitania sinking", "Munich Agreement", "Dunkirk evacuation"]),
    ("When was Pearl Harbor attacked?", "December 7, 1941", ["December 7, 1942", "September 1, 1941", "January 7, 1942"]),
    ("Who was the Prime Minister of Britain during most of World War II?", "Winston Churchill", ["Neville Chamberlain", "Clement Attlee", "Anthony Eden"]),
    ("Who was the US President during most of World War II?", "Roosevelt", ["Truman", "Wilson", "Hoover"]),
    ("What was the name of the operation for the D-Day Allied invasion of Normandy?", "Overlord", ["Barbarossa", "Torch", "Dynamo"]),
    ("In what country did D-Day take place?", "France", ["Belgium", "Netherlands", "Italy"]),
    ("Who led Nazi Germany during World War II?", "Adolf Hitler", ["Heinrich Himmler", "Joseph Goebbels", "Hermann Göring"]),
    ("What is the term for the Nazi genocide of six million Jews during WWII?", "Holocaust", ["Apartheid", "Pogrom", "Kristallnacht"]),
    ("What year did the Berlin Wall fall?", "1989", ["1985", "1991", "1987"]),
    ("What year did the Soviet Union dissolve?", "1991", ["1989", "1985", "1993"]),
    ("Who led the fight against apartheid and became South Africa's president?", "Nelson Mandela", ["Desmond Tutu", "Walter Sisulu", "Oliver Tambo"]),
    ("What was the name of the South African system of racial segregation?", "Apartheid", ["Segregation", "Slavery", "Colonialism"]),
    ("What year did the French Revolution begin?", "1789", ["1776", "1799", "1815"]),
    ("Who was the French queen executed during the French Revolution?", "Marie Antoinette", ["Josephine Bonaparte", "Marie Louise", "Anne Boleyn"]),
    ("Who defeated Napoleon at the Battle of Waterloo in 1815?", "Wellington", ["Nelson", "Kutuzov", "Marlborough"]),
    ("What ancient civilization built the Great Pyramids?", "Ancient Egyptians", ["Ancient Romans", "Ancient Greeks", "Ancient Babylonians"]),
    ("What civilization built the Colosseum in Rome?", "Ancient Romans", ["Ancient Greeks", "Byzantine Empire", "Ancient Etruscans"]),
    ("Who wrote the Declaration of Independence primarily?", "Thomas Jefferson", ["Benjamin Franklin", "John Adams", "George Washington"]),
    ("In what year was the Declaration of Independence signed?", "1776", ["1774", "1778", "1781"]),
    ("What famous speech did Martin Luther King Jr. give in 1963?", "I Have a Dream", ["Letter from Birmingham Jail", "Give Us the Ballot", "The Drum Major Instinct"]),
    ("Who was the first African-American President of the United States?", "Barack Obama", ["Bill Clinton", "Colin Powell", "Jesse Jackson"]),
    ("What year was Barack Obama first elected President?", "2008", ["2004", "2012", "2006"]),
    ("What year did Abraham Lincoln issue the Emancipation Proclamation?", "1863", ["1861", "1865", "1859"]),
    ("Who assassinated US President Abraham Lincoln?", "Booth", ["Guiteau", "Czolgosz", "Oswald"]),
    ("What disease killed an estimated one-third of Europe's population in the 14th century?", "Plague", ["Smallpox", "Cholera", "Typhus"]),
    ("What wall symbolised the division between East and West during the Cold War?", "Berlin Wall", ["Great Wall", "Hadrian's Wall", "Checkpoint Charlie"]),
    ("Who was the first person to fly solo non-stop across the Atlantic Ocean?", "Charles Lindbergh", ["Amelia Earhart", "Howard Hughes", "Orville Wright"]),
    ("Who were the Wright Brothers famous for?", "Flight", ["Automobile", "Telephone", "Rocketry"]),
    ("What treaty officially ended World War I?", "Treaty of Versailles", ["Treaty of Paris", "Treaty of Brest-Litovsk", "Treaty of Trianon"]),
    ("What organization was created after WWI to maintain world peace?", "League of Nations", ["The United Nations", "Concert of Europe", "Council of Europe"]),
    ("What replaced the League of Nations after World War II?", "UN", ["NATO", "IMF", "EU"]),
    ("In what year was the United Nations founded?", "1945", ["1919", "1948", "1944"]),
    ("What was the Manhattan Project?", "US nuclear weapons program", ["New York rebuilding plan", "Code name for D-Day", "A German spy network"]),
    ("What plan helped rebuild Western Europe after World War II?", "Marshall Plan", ["Monroe Doctrine", "Truman Doctrine", "Eisenhower Doctrine"]),
    ("What famous structure was a gift from France to the USA?", "Statue of Liberty", ["Empire State Building", "Golden Gate Bridge", "Grand Central Terminal"]),
    ("In what year was the Magna Carta signed?", "1215", ["1066", "1189", "1300"]),
    ("What famous battle was fought in England in 1066?", "Battle of Hastings", ["Battle of Agincourt", "Battle of Waterloo", "Battle of Bosworth"]),
    ("Who led the Norman Conquest of England in 1066?", "William", ["Harold", "Richard", "Henry"]),
    ("In what year did Columbus first reach the Americas?", "1492", ["1488", "1498", "1502"]),
    ("Who was Christopher Columbus sailing for when he reached the Americas?", "Spain", ["Portugal", "England", "Italy"]),
    ("Who was the first to circumnavigate the globe?", "Magellan", ["Columbus", "Drake", "Cook"]),
    ("What famous Greek philosopher was forced to drink hemlock?", "Socrates", ["Plato", "Aristotle", "Pythagoras"]),
    ("Who tutored Alexander the Great?", "Aristotle", ["Plato", "Socrates", "Diogenes"]),
    ("What empire was ruled by Julius Caesar?", "Roman Empire", ["Greek Empire", "Ottoman Empire", "Byzantine Empire"]),
    ("Who assassinated Julius Caesar?", "Brutus", ["Antony", "Pompey", "Octavian"]),
    ("What island was Napoleon exiled to after his final defeat?", "Saint Helena", ["Elba Island", "Easter Island", "Cape Verde"]),
    ("What island was Napoleon born on?", "Corsica", ["Elba", "Sardinia", "Sicily"]),
    ("What was the name of the US Civil War battle with the most casualties?", "Gettysburg", ["Antietam", "Shiloh", "Chickamauga"]),
    ("What year did the American Civil War begin?", "1861", ["1858", "1865", "1863"]),
    ("What year did the American Civil War end?", "1865", ["1863", "1867", "1860"]),
    ("Who was the US president during the Civil War?", "Lincoln", ["Grant", "Johnson", "Buchanan"]),
    ("What year did the Great Depression begin?", "1929", ["1927", "1931", "1933"]),
    ("Who was the leader of China's Communist revolution?", "Mao Zedong", ["Zhou Enlai", "Deng Xiaoping", "Chiang Kai-shek"]),
    ("What year did the People's Republic of China be founded?", "1949", ["1945", "1950", "1948"]),
    ("Who led the Indian independence movement against British rule?", "Gandhi", ["Nehru", "Patel", "Ambedkar"]),
    ("In what year did India gain independence from Britain?", "1947", ["1945", "1950", "1944"]),
    ("What year did the Russian Revolution occur?", "1917", ["1905", "1914", "1920"]),
    ("Who led the Bolshevik Revolution in Russia?", "Vladimir Lenin", ["Leon Trotsky", "Joseph Stalin", "Karl Marx"]),
    ("What was the name of the German invasion of the Soviet Union in 1941?", "Barbarossa", ["Overlord", "Dynamo", "Typhoon"]),
    ("What year did the Korean War begin?", "1950", ["1945", "1953", "1948"]),
    ("What year did the Vietnam War end?", "1975", ["1973", "1970", "1977"]),
    ("What assassination triggered World War I?", "Assassination of Archduke Franz Ferdinand", ["Assassination of Tsar Nicholas II", "Assassination of the French President", "Assassination of the British King"]),
    ("Where was Archduke Franz Ferdinand assassinated?", "Sarajevo", ["Vienna", "Berlin", "Prague"]),
    ("What country was the first to give women the right to vote (1893)?", "New Zealand", ["South Australia", "United States", "Great Britain"]),
    ("In what year did women in the USA gain the right to vote?", "1920", ["1918", "1915", "1924"]),
    ("What was the Cold War?", "A superpower geopolitical standoff", ["An Arctic territorial war", "A Eurasian trade war", "A nuclear war simulation"]),
    ("What year did the Cold War begin (approximately)?", "1947", ["1945", "1950", "1953"]),
    ("What was the Cuban Missile Crisis?", "A 1962 Soviet missile standoff", ["A Cuban revolution against Spain", "A US invasion of Cuba", "A naval battle near Cuba"]),
    ("What year was the Cuban Missile Crisis?", "1962", ["1960", "1965", "1958"]),
    ("Who was the Soviet leader during the Cuban Missile Crisis?", "Nikita Khrushchev", ["Joseph Stalin", "Leonid Brezhnev", "Mikhail Gorbachev"]),
    ("Who was US President during the Cuban Missile Crisis?", "Kennedy", ["Eisenhower", "Johnson", "Nixon"]),
    ("Who was the first US President to be assassinated?", "Lincoln", ["Garfield", "McKinley", "Kennedy"]),
    ("Who assassinated John F. Kennedy?", "Oswald", ["Ruby", "Booth", "Ray"]),
    ("What year was JFK assassinated?", "1963", ["1961", "1965", "1960"]),
    ("What city was JFK assassinated in?", "Dallas", ["Washington", "Memphis", "Chicago"]),
    ("Who assassinated Martin Luther King Jr.?", "Ray", ["Oswald", "Booth", "Sirhan"]),
    ("What famous wall was built in China to protect against invasions?", "Great Wall", ["Hadrian's Wall", "Maginot Line", "Berlin Wall"]),
    ("What empire did Genghis Khan found?", "Mongol Empire", ["Ottoman Empire", "Chinese Empire", "Timurid Empire"]),
    ("What ancient wonder is still standing today?", "Pyramid", ["Colossus", "Lighthouse", "Mausoleum"]),
    ("What event started the stock market crash of 1929?", "Black Tuesday panic", ["German bank failures", "US government default", "Britain leaving gold"]),
    ("What country dropped atomic bombs on Japan in 1945?", "USA", ["Britain", "Germany", "China"]),
    ("What Japanese city was hit by the first atomic bomb?", "Hiroshima", ["Nagasaki", "Tokyo", "Osaka"]),
    ("What is the Silk Road?", "Ancient Eurasian trade network", ["British colonial railway line", "A Sahara desert route", "A Roman road network"]),
    ("Who was the first woman to win a Nobel Prize?", "Curie", ["Nightingale", "Stowe", "Earhart"]),
    ("What was the name of the Nazi concentration camp that became most famous?", "Auschwitz", ["Dachau", "Treblinka", "Bergen-Belsen"]),
    ("What ancient city was famously destroyed by the eruption of Mount Vesuvius?", "Pompeii", ["Herculaneum", "Rome", "Carthage"]),
    ("What empire ruled most of the Middle East and North Africa for centuries until WWI?", "Ottoman Empire", ["Byzantine Empire", "Mongol Empire", "Safavid Empire"]),
    ("When did the Ottoman Empire officially end?", "1922", ["1918", "1919", "1924"]),
    ("What was the Boston Tea Party?", "A 1773 colonial tea protest", ["A British diplomatic Boston meeting", "The first US Congress meeting", "A revolutionary war sea battle"]),
    ("What year did the American War of Independence officially end?", "1783", ["1776", "1781", "1787"]),
    ("Who was Margaret Thatcher?", "First female British PM", ["A British wartime queen", "A Labour Party reformer", "A wartime resistance leader"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("Who was the first Emperor of China?", "Qin Shi Huang", ["Han Wu Di", "Tang Tai Zong", "Sui Wen Di"]),
    ("What dynasty was Qin Shi Huang the founder of?", "Qin Dynasty", ["Han Dynasty", "Tang Dynasty", "Zhou Dynasty"]),
    ("Who founded the Roman Republic?", "No single founder", ["Romulus and Remus", "Gaius Julius Caesar", "Marcus Tullius Cicero"]),
    ("In what year was the Roman Empire officially divided into East and West?", "395 AD", ["330 AD", "476 AD", "410 AD"]),
    ("In what year did the Western Roman Empire fall?", "476 AD", ["410 AD", "395 AD", "527 AD"]),
    ("What Byzantine Emperor reconquered much of the old Western Roman territories?", "Justinian", ["Constantine", "Theodosius", "Heraclius"]),
    ("Who was Cleopatra VII?", "Egypt's last Ptolemaic ruler", ["A Roman imperial empress", "A Greek philosopher queen", "A Nubian warrior queen"]),
    ("Who was Cleopatra's most famous Roman ally and lover?", "Antony", ["Brutus", "Augustus", "Pompey"]),
    ("What battle in 31 BC ended the Roman civil war and made Octavian supreme ruler?", "Battle of Actium", ["Battle of Philippi", "Battle of Pharsalus", "Battle of Zama"]),
    ("What was the name given to Octavian after he became Rome's first emperor?", "Augustus", ["Caesar", "Princeps", "Imperator"]),
    ("What Persian king invaded Greece in 480 BC?", "Xerxes", ["Darius", "Artaxerxes", "Cyrus"]),
    ("What Greek victory ended the Persian invasion in 480-479 BC?", "Salamis and Plataea", ["Battle of Marathon", "Battle of Thermopylae", "Battle of Mycale"]),
    ("What famous battle saw Alexander the Great defeat Darius III finally?", "Battle of Gaugamela", ["Battle of Issus", "Battle of Granicus", "Battle of Hydaspes"]),
    ("In what year did Alexander the Great die?", "323 BC", ["326 BC", "320 BC", "315 BC"]),
    ("What civilization produced the Code of Hammurabi?", "Babylonian", ["Sumerian", "Assyrian", "Egyptian"]),
    ("What does the Code of Hammurabi represent?", "An early legal code", ["A military strategy manual", "An ancient religious text", "An ancient trade agreement"]),
    ("Who was Charlemagne?", "A Frankish king", ["A Byzantine emperor", "A Viking leader", "A Saxon duke"]),
    ("In what year was Charlemagne crowned Emperor of the Romans?", "800 AD", ["768 AD", "814 AD", "792 AD"]),
    ("What was the Feudal System?", "A medieval social hierarchy", ["A Roman tax system", "A Greek democratic structure", "A Byzantine trade network"]),
    ("What was the Black Death caused by?", "Yersinia pestis bacteria", ["Airborne viral spread", "Polluted water sources", "Fungal grain contamination"]),
    ("What year did the Black Death reach Europe?", "1347", ["1300", "1350", "1400"]),
    ("How many Crusades are generally recognized as major?", "Nine", ["Three", "Seven", "Twelve"]),
    ("Who called for the First Crusade in 1095?", "Pope Urban II", ["Pope Gregory VII", "Pope Clement V", "Pope Innocent III"]),
    ("What city were the Crusades primarily aimed at capturing?", "Jerusalem", ["Constantinople", "Damascus", "Antioch"]),
    ("Who was Joan of Arc?", "A French commander", ["A French queen", "An English spy", "A reforming nun"]),
    ("In what year was Joan of Arc burned at the stake?", "1431", ["1419", "1453", "1428"]),
    ("What were the Hundred Years War years approximately?", "1337-1453", ["1299-1399", "1400-1500", "1350-1450"]),
    ("What invention by Gutenberg transformed literacy and information?", "Printing press", ["Woodblock printing", "Paper mill", "Ballpoint pen"]),
    ("In what year did Gutenberg produce the first printed Bible?", "1455", ["1440", "1480", "1500"]),
    ("What was the Protestant Reformation?", "A Protestant reform movement", ["A Catholic pagan mission", "A papal political revolution", "A Renaissance art movement"]),
    ("Who started the Protestant Reformation by nailing theses to a church door?", "Martin Luther", ["John Calvin", "John Wycliffe", "Jan Hus"]),
    ("In what year did Luther post his 95 Theses?", "1517", ["1509", "1521", "1530"]),
    ("What was the Spanish Inquisition?", "A Catholic orthodoxy tribunal in Spain", ["A Spanish campaign against the Moors", "A campaign to colonize the Americas", "A movement expelling Jews from Europe"]),
    ("Who was the first Mughal Emperor of India?", "Babur", ["Akbar", "Aurangzeb", "Humayun"]),
    ("Who was the most celebrated Mughal emperor, known for religious tolerance?", "Akbar", ["Babur", "Humayun", "Aurangzeb"]),
    ("Who built the Taj Mahal?", "Shah Jahan", ["Bahadur Shah", "Akbar Shah", "Aurangzeb Alamgir"]),
    ("What was the Meiji Restoration?", "Return to imperial rule", ["Japan's surrender in WWII", "A Japanese religious revolution", "Japan's first democratic election"]),
    ("What year did the Meiji Restoration occur?", "1868", ["1854", "1889", "1900"]),
    ("Who signed the Emancipation Proclamation?", "Lincoln", ["Grant", "Seward", "Douglass"]),
    ("What was the Reconstruction era?", "The rebuilding of the postwar South", ["The age of transcontinental railroad building", "The rebuilding of Washington after 1812", "The economic recovery after the Depression"]),
    ("Who was the first US President to be impeached?", "Andrew Johnson", ["Bill Clinton", "Richard Nixon", "Donald Trump"]),
    ("What was the Monroe Doctrine?", "A US policy opposing colonialism", ["A westward US expansion plan", "A trade agreement with Britain", "A policy of US isolationism"]),
    ("What was the Mexican-American War (1846-1848) fought over?", "Texas annexation and disputed territory", ["Control of the Mississippi River", "US invasion of Mexico City", "Slavery in newly acquired territories"]),
    ("What was the Opium War in China?", "A war opening Chinese trade", ["A Chinese war against dealers", "A civil war inside China", "A Mongol invasion of China"]),
    ("What was the Scramble for Africa?", "European colonization of Africa, 1881-1914", ["African tribal wars over land", "A rush for African gold", "A European slave trade competition"]),
    ("What conference divided Africa among European powers in 1884-85?", "Berlin Conference", ["Vienna Congress", "Versailles Treaty", "Geneva Convention"]),
    ("What was the Boer War?", "A British conflict with Boer republics", ["A British conflict with Zulu kingdom", "A slave rebellion in South Africa", "A Dutch colonial war in Indonesia"]),
    ("Who was the first Prime Minister of Australia?", "Edmund Barton", ["Alfred Deakin", "John Curtin", "Robert Menzies"]),
    ("What year did Australia federate as a nation?", "1901", ["1888", "1910", "1899"]),
    ("What was the Gallipoli Campaign?", "A failed Allied Dardanelles campaign", ["A French campaign against Istanbul", "A British invasion of Egypt", "A German Middle East offensive"]),
    ("What was the Battle of the Somme?", "A 1916 battle with million casualties", ["A WWI North Sea naval battle", "A German spring offensive in 1918", "A WWI Middle Eastern desert battle"]),
    ("What was the Schlieffen Plan?", "Germany's plan to defeat France quickly", ["A German plan to invade Britain", "A German naval blockade of Britain", "A German defensive Western Front plan"]),
    ("What was the Bolshevik Revolution of 1917?", "Lenin's Bolsheviks seizing power in Russia", ["The overthrow of Tsar Nicholas II", "A peasant revolt across all Russia", "A military coup against the Bolsheviks"]),
    ("When was Tsar Nicholas II abdicated?", "March 1917", ["November 1917", "February 1918", "January 1917"]),
    ("What was the Weimar Republic?", "Germany's interwar democracy", ["The Kaiser's Empire", "Austria's postwar republic", "Post-WWII West Germany"]),
    ("What was hyperinflation in Weimar Germany?", "Extreme 1923 price rises", ["Overproduction of German steel", "Trade surplus causing imbalances", "Government overspending on welfare"]),
    ("What was the Spanish Civil War (1936-1939)?", "Republican government against Franco's Nationalist rebels", ["A war between Spain and Portugal", "A revolt against the Spanish monarchy", "A peasant revolution against Spanish landlords"]),
    ("Who won the Spanish Civil War?", "Franco's Nationalists", ["The Republicans", "The Communists", "The Anarchists"]),
    ("What was the Night of the Long Knives?", "A 1934 Nazi party purge", ["The night WWI officially ended", "A mass pogrom against Jews", "The Nazi seizure of parliament"]),
    ("What was Kristallnacht?", "A 1938 pogrom", ["Berlin Wall's fall", "The Reichstag fire", "A WWI battle"]),
    ("What was the Lend-Lease Act?", "A program supplying Allied war materials", ["A law lending money to Europe", "A plan to rebuild postwar Europe", "A program to recruit European soldiers"]),
    ("What was Operation Market Garden?", "A failed airborne operation", ["The D-Day Normandy landings", "The Allied Rhine crossing", "The liberation of Paris"]),
    ("What was the Battle of Stalingrad?", "The Eastern Front's turning point", ["The German siege of Moscow", "Germany's first North African defeat", "The Soviet capture of Berlin"]),
    ("What was the Nuremberg Trials?", "Postwar trials of Nazi leaders", ["A WWI peace negotiation series", "Trials of American communist spies", "Trials of Japanese war criminals"]),
    ("What was the Iron Curtain?", "The Cold War political divide", ["A literal fortified German barrier", "A Soviet missile defense system", "A Baltic Sea naval blockade"]),
    ("Who coined the phrase 'Iron Curtain'?", "Churchill", ["Truman", "Stalin", "Marshall"]),
    ("What was the Truman Doctrine?", "A 1947 US containment policy", ["A plan to rebuild Europe", "A US nuclear deterrence strategy", "A policy to contain Japan"]),
    ("What was the Korean War (1950-1953)?", "A UN coalition against North Korea", ["A civil war in Korea alone", "A war between Japan and Korea", "A Soviet invasion of South Korea"]),
    ("What was the Bay of Pigs Invasion?", "A failed exile invasion of Cuba", ["A Soviet naval incursion near Florida", "Cuba's attempt to invade the USA", "The 1962 US blockade of Cuba"]),
    ("What was the Prague Spring?", "A crushed Czechoslovak liberalisation attempt", ["A Czech revolt against Germany", "Soviet reforms across Eastern Europe", "A student movement in Poland"]),
    ("What was the Cultural Revolution in China?", "Mao's campaign against traditional elements", ["A Chinese artistic golden age", "Deng Xiaoping's economic reform programme", "China's adoption of Western culture"]),
    ("What was the Tiananmen Square massacre?", "A violent military crackdown", ["A peaceful democratic transition", "A successful popular uprising", "A Taiwanese independence rally"]),
    ("Who was Mikhail Gorbachev?", "The last Soviet reformist leader", ["The last Tsar of Russia", "A hardline Cold War leader", "The first Russian Federation leader"]),
    ("What were glasnost and perestroika?", "Soviet openness and restructuring", ["Soviet nuclear deterrence strategies", "Cold War spy programs", "Warsaw Pact expansion policies"]),
    ("What was the Gulf War (1990-1991)?", "A coalition war against Iraq", ["Iraq's long war against Iran", "A Saudi Arabia Yemen war", "The US invasion of Afghanistan"]),
    ("Who ordered the invasion of Kuwait in 1990?", "Saddam Hussein", ["Muammar Gaddafi", "Ayatollah Khomeini", "King Hussein"]),
    ("What was the Rwandan Genocide?", "A 1994 genocide of Tutsi", ["A civil war ending colonialism", "A famine causing mass starvation", "A rebellion against Belgian colonialism"]),
    ("What year did apartheid officially end in South Africa?", "1994", ["1990", "1996", "1992"]),
    ("What was the Kyoto Protocol?", "A 1997 greenhouse emissions reduction treaty", ["A trade agreement between Pacific nations", "A 1968 nuclear weapons nonproliferation treaty", "A UN declaration on human rights"]),
    ("What attacks on the US occurred on September 11, 2001?", "Hijacked airliners struck America", ["Iraq bombed US bases", "Taliban attacked US embassies", "North Korea launched missiles"]),
    ("What was the Arab Spring?", "Arab democratic protest wave", ["A Middle East boom", "A North African revival", "An Israeli-Palestinian peace process"]),
    ("What was the Partition of India in 1947?", "Division into India and Pakistan", ["India's internal division into states", "Bangladesh breaking away from India", "The division of Kashmir alone"]),
    ("Who was the first Prime Minister of India?", "Jawaharlal Nehru", ["Mahatma Gandhi", "Vallabhbhai Patel", "B.R. Ambedkar"]),
    ("What was the Great Leap Forward?", "Mao's catastrophic industrialisation campaign", ["China's 1980s economic miracle", "A Taiwan military campaign", "Deng Xiaoping's market reforms"]),
    ("What was the Iran-Iraq War?", "A 1980s war between Iran and Iraq", ["A US war against Iraq in 1985", "A war between Iran and Saudi Arabia", "Iraq's surprise invasion of Kuwait in 1990"]),
    ("What was the Suez Crisis?", "Egypt's Canal nationalization crisis", ["A WWI Canal battle", "A 1967 Arab-Israeli war", "A Cold War standoff"]),
    ("What was the Berlin Airlift?", "A Western effort supplying West Berlin", ["A Soviet airdrop to West Berlin", "An Allied bombing campaign on Berlin", "A US evacuation from West Berlin"]),
    ("What was the Warsaw Pact?", "A Soviet bloc military alliance", ["A peace treaty after WWII", "A communist nations trade agreement", "A nuclear arms control treaty"]),
    ("What was NATO?", "A 1949 Atlantic military alliance", ["A UN peacekeeping coordination body", "A post-WWII economic recovery plan", "A Cold War nuclear agreement"]),
    ("Who was Che Guevara?", "An Argentine Marxist Cuban revolutionary", ["The first Cuban revolutionary leader", "A Colombian communist guerrilla leader", "A Soviet-backed rebel in Angola"]),
    ("What was SALT I?", "A 1972 nuclear arms treaty", ["A 1945 nuclear non-proliferation treaty", "A 1970s superpower trade deal", "A UN arms inspection protocol"]),
    ("What was the Gulf of Tonkin incident?", "A 1964 alleged attack justifying Vietnam escalation", ["The first US military combat in Vietnam", "A major 1965 Gulf of Tonkin battle", "A peace negotiation that failed in 1964"]),
    ("What is the 38th Parallel significance in Korean history?", "The line dividing the two Koreas", ["The first US combat front line", "A UN-mandated ceasefire line from 1951", "A line Japan drew during occupation"]),
    ("What was the Domino Theory?", "Communism spreading to neighbours", ["A nuclear deterrence theory", "An economic trade model", "A CIA covert doctrine"]),
    ("What was Mao Zedong's Long March (1934-35)?", "A Communist retreat that became founding myth", ["Mao's victory march after defeating the Nationalists", "A propaganda campaign for the Cultural Revolution", "China's border patrol along the Soviet Union"]),
    ("What was the Bantustan system under apartheid?", "Rural homelands denying Black citizenship", ["A system of pass laws", "Separate educational institutions under apartheid", "A Black trade union system"]),
    ("What is the ANC?", "The African National Congress", ["The African National Coalition", "A South African union", "A Soviet liberation army"]),
    ("What were the Camp David Accords?", "1978 peace agreements between Egypt and Israel", ["A 1967 ceasefire after the Six-Day War", "A 1973 ceasefire after Yom Kippur War", "A 1979 Israeli and Jordanian peace treaty"]),
    ("What was the Yom Kippur War?", "The 1973 Arab-Israeli war", ["The 1967 Six-Day War", "The 1948 independence war", "The 1956 Suez Crisis"]),
    ("What was the Six-Day War?", "The 1967 Israeli victory over Arab states", ["A 1948 Arab war against Israeli independence", "A 1973 surprise Arab attack on Israel", "A 1956 conflict over the Suez Canal"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is historiography?", "The study of historical writing practices", ["The live recording of current events", "The practice of preserving ancient artefacts", "The science of dating ancient objects"]),
    ("What is the Annales school of history?", "A French social history school", ["A school of diplomatic history", "A German military history school", "A British empiricist source school"]),
    ("Who founded the Annales school?", "Bloch and Febvre", ["Braudel and Febvre", "Michelet and Bloch", "Curtius and Braudel"]),
    ("What is 'primary source' in historical research?", "An original document or artefact", ["A secondary historical event analysis", "A textbook summary of events", "The most important topic source"]),
    ("What is the 'longue durée' concept in history?", "Slow structural forces that shape history", ["A French term for brief events", "A method of oral history collection", "A calendar used in medieval France"]),
    ("What was the Peloponnesian War?", "A war between Athens and Sparta", ["A Persian land invasion of Greece", "A war between Macedonia and Athens", "A Greek civil war ending democracy"]),
    ("Who wrote 'The History of the Peloponnesian War'?", "Thucydides", ["Herodotus", "Xenophon", "Polybius"]),
    ("Who is called the 'Father of History'?", "Herodotus", ["Thucydides", "Xenophon", "Polybius"]),
    ("What is the Rosetta Stone?", "A decree in three scripts", ["The founding stone of Rome", "An ancient Greek treaty stone", "The cornerstone of the Parthenon"]),
    ("Who deciphered the Rosetta Stone?", "Jean-François Champollion", ["Thomas Young", "Howard Carter", "Giovanni Belzoni"]),
    ("What was the Punic Wars between Rome and Carthage?", "Three wars ending Carthage's power", ["One decisive war, 146 BC", "Wars between Rome and Africa", "Conflicts over control of Greece"]),
    ("Who was Hannibal Barca?", "A Carthaginian general", ["A Roman dictator", "A Greek general", "A Macedonian admiral"]),
    ("What was the Pax Romana?", "Roman Empire's long peace", ["A Carthaginian peace treaty", "Augustus Caesar's reign only", "Rome's occupation of Britannia"]),
    ("What was the Edict of Milan?", "A 313 AD toleration decree", ["A law banning gladiatorial games", "A tax code by Diocletian", "A decree reuniting the Empire"]),
    ("What was the Schism of 1054?", "The Catholic and Orthodox split", ["The Reformation breaking from Rome", "The Holy Roman Empire division", "A split within Orthodox Church"]),
    ("What was the Investiture Controversy?", "A Pope versus Emperor conflict", ["A dispute over Bible translation", "A conflict over Crusade leadership", "A tax dispute over bishops"]),
    ("What was the Peace of Westphalia (1648)?", "Treaties ending the Thirty Years War", ["A treaty ending Hundred Years War", "A peace between Spain and Portugal", "A settlement ending English Civil War"]),
    ("What was the Thirty Years War?", "A 1618-1648 war mostly in Germany", ["A conflict between France and England", "A series of English civil wars", "A war between Spain and Netherlands"]),
    ("What was the English Civil War?", "Parliamentarians against Royalists under Charles I", ["A war between England and Scotland", "A war between Protestants and Catholics", "A revolution ending the Tudor dynasty"]),
    ("Who led the Parliamentarians in the English Civil War?", "Oliver Cromwell", ["Thomas Fairfax", "John Pym", "Robert Blake"]),
    ("What was the Glorious Revolution of 1688?", "The bloodless overthrow of James II", ["The English Civil War of 1642", "The public execution of Charles I", "The formation of the United Kingdom"]),
    ("What was the Congress of Vienna (1814-1815)?", "A conference redrawing Europe", ["A treaty ending WWI", "A League formation meeting", "A Revolutionary War settlement"]),
    ("What was Romanticism as a historical movement?", "A reaction against rationalism", ["A romantic relationships movement", "A Catholic religious revival", "A scientific method revolution"]),
    ("What was the Enlightenment?", "A rationalist intellectual movement", ["A Renaissance artistic movement", "A Protestant religious reform", "A French revolutionary party"]),
    ("Who wrote 'The Social Contract'?", "Rousseau", ["Locke", "Hobbes", "Voltaire"]),
    ("Who wrote 'Leviathan', arguing for strong central authority?", "Hobbes", ["Locke", "Rousseau", "Montesquieu"]),
    ("Who developed the concept of separation of powers?", "Montesquieu", ["Voltaire", "Rousseau", "Locke"]),
    ("What was the Second Great Awakening?", "A Protestant revival in America", ["A seventeenth century Puritan migration", "A Catholic Latin American mission", "A Buddhist revival in Asia"]),
    ("What was the Concert of Europe?", "A system of great power cooperation", ["A musical movement in 19th-century Europe", "A military alliance replacing the League", "A trade agreement among European nations"]),
    ("What was the Revolutions of 1848?", "Liberal and nationalist European revolutions", ["Only the French 1848 revolution", "Socialist revolutions inspired by Marx", "Revolutions caused solely by famine"]),
    ("What was the Unification of Italy?", "The Risorgimento creating Italy's kingdom", ["Italy's unification under ancient Rome", "Mussolini's consolidation of Italian regions", "The 1849 Roman Republic founding"]),
    ("Who is called the 'Father of the Italian Unification'?", "Cavour", ["Garibaldi", "Mazzini", "Crispi"]),
    ("What was the Unification of Germany?", "Bismarck's 1871 German Empire creation", ["Napoleon's confederation of German states", "The Holy Roman Empire's consolidation", "The Weimar Republic's 1919 founding"]),
    ("What is Social Darwinism?", "Darwinism applied to society", ["Darwin's own social theory", "A British eugenics policy", "A German philosophical movement"]),
    ("What was the Sykes-Picot Agreement?", "A 1916 secret deal dividing Ottoman lands", ["A 1919 treaty redrawing Middle East borders", "A WWI alliance between Britain and France", "A 1920 League of Nations mandate system"]),
    ("What was the Balfour Declaration?", "A 1917 British Jewish homeland pledge", ["A 1919 Ottoman Empire peace settlement", "A 1948 UN declaration founding Israel", "A British policy of Arab self-determination"]),
    ("What was the Easter Rising of 1916?", "An Irish republican uprising against Britain", ["A religious revolt across Ireland 1916", "The founding of the Irish Republic", "A Protestant rebellion in Northern Ireland"]),
    ("What was the Partition of Ireland?", "The 1921 split into two states", ["The equal division of all Ireland", "The union of Ireland and Scotland", "The independence of both Irelands simultaneously"]),
    ("What was the Great Famine in Ireland?", "A potato blight famine killing millions", ["A 1900s famine caused by drought", "An eighteenth century wartime food shortage", "A Scottish famine affecting Irish immigrants"]),
    ("What was the Scramble for Africa's approximate period?", "1881-1914", ["1820-1870", "1850-1900", "1900-1945"]),
    ("What was the Haitian Revolution (1791-1804)?", "A slave revolt creating Haiti", ["A revolution against Spanish colonialism", "A French takeover of Hispaniola", "A British conquest of Saint-Domingue"]),
    ("Who led the Haitian Revolution?", "Louverture", ["Bolívar", "Napoleon", "Mackandal"]),
    ("What was the Mesoamerican civilization known for its complex calendar and astronomy?", "Maya civilization", ["Aztec civilization", "Olmec civilization", "Inca civilization"]),
    ("What was the capital city of the Aztec Empire?", "Tenochtitlan", ["Teotihuacan", "Tikal", "Cuzco"]),
    ("Who conquered the Aztec Empire for Spain?", "Cortés", ["Pizarro", "Balboa", "Alvarado"]),
    ("Who conquered the Inca Empire for Spain?", "Pizarro", ["Cortés", "Balboa", "Alvarado"]),
    ("What was the Columbian Exchange?", "Plants, animals, diseases crossing oceans", ["Columbus's trade deals with natives", "A Spanish colonial tax system", "A prisoner exchange with natives"]),
    ("What was the Triangular Trade?", "A transatlantic slave trade network", ["A spice route to Europe", "A Spain Portugal England alliance", "A trade system inside Africa"]),
    ("What was the Battle of Lepanto (1571)?", "A Holy League victory over Ottomans", ["A battle that ended the Crusades", "The first Ottoman victory over Europe", "A Caribbean battle between rival fleets"]),
    ("What was the Seven Years War (1756-1763)?", "A global war between European powers", ["A war between Prussia and Austria", "A colonial war within the Americas", "A religious war in central Europe"]),
    ("What was the outcome of the Seven Years War for Britain?", "Britain gained global colonial dominance", ["Britain lost its American colonies", "Britain and France partitioned Europe", "Britain withdrew from colonial competition"]),
    ("What was the Congress of Vienna's main purpose?", "To prevent future European wars", ["To establish a European Union", "To divide Napoleon's conquered lands", "To create a democratic Europe"]),
    ("What was the Crimean War?", "Britain, France, Ottomans against Russia", ["A WWI Eastern Front campaign", "A Russo-Japanese war over Manchuria", "A civil war within Russia"]),
    ("What was Florence Nightingale's significance in the Crimean War?", "She reformed military nursing", ["She brokered a treaty", "She led cavalry charges", "She invented modern surgery"]),
    ("What was the Opium Wars' long-term impact on China?", "Unequal treaties and lost sovereignty", ["Rapid Chinese modernisation and industrialisation", "China becoming a Western colony", "A Chinese victory reversing later"]),
    ("What were the Unequal Treaties in Chinese history?", "Agreements imposed on China militarily", ["Trade agreements negotiated between equals", "Treaties China imposed on neighbours", "Agreements Japan forced on China"]),
    ("What was the Taiping Rebellion?", "A massive Chinese civil war", ["A Japanese invasion of China", "An anti-colonial uprising against Britain", "A Mongol invasion of China"]),
    ("Who was Otto von Bismarck?", "The Prussian chancellor unifying Germany", ["A German general in WWI", "Founder of the Weimar Republic", "A philosopher inspiring German nationalism"]),
    ("What is 'Realpolitik'?", "Politics based on practical considerations", ["A German form of democracy", "A Marxist economic policy doctrine", "A diplomatic method using idealism"]),
    ("What was the Dreyfus Affair?", "A French treason scandal", ["A WWI spy scandal", "A British colonial cover-up", "A French revolutionary trial"]),
    ("Who wrote 'J'Accuse' during the Dreyfus Affair?", "Émile Zola", ["Victor Hugo", "Alexandre Dumas", "Charles Péguy"]),
    ("What was Pan-Africanism?", "Solidarity and unity among Africans", ["A single African government movement", "A 19th-century European colonial ideology", "A mass African repatriation movement"]),
    ("Who was Marcus Garvey?", "A Jamaican Black nationalist", ["The NAACP's first leader", "A civil rights leader", "A Jamaican independence leader"]),
    ("What was the Zimmermann Telegram?", "A German alliance offer to Mexico", ["A British secret offer to Germany", "A French request for US troops", "A Russian call for separate peace"]),
    ("What was the Fourteen Points?", "Wilson's 1918 postwar peace plan", ["A German armistice peace proposal", "A British war aims document", "A peace plan rejected universally"]),
    ("What was the Washington Naval Treaty (1922)?", "An agreement limiting naval powers", ["A Pacific War ending treaty", "A US-Japan bilateral trade agreement", "A naval alliance against Germany"]),
    ("What was the Dawes Plan?", "A 1924 plan restructuring German war reparations", ["A British plan to rebuild postwar Germany", "A US plan for European economic recovery", "A German plan to avoid WWI reparations"]),
    ("What was the Holocaust's systematic killing centre known as?", "Extermination camp", ["Concentration camp", "Labour camp", "Internment camp"]),
    ("What was the Wannsee Conference?", "A 1942 meeting coordinating genocide", ["A meeting planning USSR invasion", "A Nazi-Soviet diplomatic summit meeting", "A German war crimes tribunal"]),
    ("What was the Atlantic Charter?", "A 1941 postwar goals declaration", ["A secret US-UK military alliance", "A naval Atlantic shipping treaty", "The founding document of NATO"]),
    ("What was the Bretton Woods Agreement?", "A 1944 monetary system agreement", ["A post-war European currency union", "A gold standard replacement deal", "A peace treaty ending WWII"]),
    ("What was Decolonization?", "Former colonies gaining independence postwar", ["Removing colonial goods from Europe", "Europeans returning home from colonies", "A UN colonial reparations program"]),
    ("What was the Non-Aligned Movement?", "Nations avoiding both Cold War blocs", ["A military alliance between African nations", "A trade bloc opposing the West", "A movement of China's closest allies"]),
    ("Who was Patrice Lumumba?", "Congo's first prime minister", ["A Kenyan independence leader", "A South African activist", "A Ghanaian prime minister"]),
    ("What was the Space Race?", "A superpower spaceflight competition", ["An ICBM development race", "A commercial satellite competition", "A scientific cooperation program"]),
    ("What was Sputnik?", "The first artificial Earth satellite", ["The first US space shuttle", "The first lunar orbiter satellite", "A Soviet reconnaissance spy satellite"]),
    ("Who was the first woman in space?", "Valentina Tereshkova", ["Svetlana Savitskaya", "Sally Ride", "Christa McAuliffe"]),
    ("What was the My Lai Massacre?", "A 1968 massacre of civilians", ["A North Vietnamese troop ambush", "A South Vietnamese government atrocity", "A major Tet Offensive battle"]),
    ("What was the Tet Offensive?", "A 1968 coordinated North Vietnamese attack", ["The final North Vietnamese victory 1975", "A US surprise attack on Hanoi", "The first decisive major US victory"]),
    ("What was détente?", "A 1970s easing of tensions", ["A French policy of neutrality", "A complete Cold War end", "A Soviet influence expansion strategy"]),
    ("What was the Helsinki Accords (1975)?", "An agreement recognizing European borders", ["A nuclear arms reduction treaty", "A Korean War peace treaty", "A Cold War trade agreement"]),
    ("What was the Iran Hostage Crisis?", "Iranian revolutionaries captured US diplomats", ["An Iranian naval vessel attack", "A US bombing of Tehran", "A failed US Iran invasion"]),
    ("What caused the fall of the Romanov dynasty?", "WWI failures, hardship and political unrest", ["A palace coup by Lenin's Bolsheviks", "A revolution financed by German bankers", "A military mutiny over food shortages"]),
    ("What was the Gulag?", "The Soviet forced labour camps", ["A Soviet secret police force", "A Soviet nuclear weapons programme", "Soviet internal exile to Siberia"]),
    ("What was the Treaty of Brest-Litovsk?", "A 1918 peace removing Russia from WWI", ["A 1919 peace treaty redrawn after WWI", "A 1917 armistice between Germany and France", "A 1918 agreement creating League of Nations"]),
    ("What was the Molotov-Ribbentrop Pact?", "A 1939 German Soviet pact dividing Europe", ["A 1939 German and Japanese military alliance", "A 1938 agreement letting Germany annex Czechoslovakia", "A 1940 Soviet and Finnish ceasefire deal"]),
    ("What was the Anschluss?", "The 1938 annexation of Austria", ["Germany's occupation of the Rhineland", "Germany's annexation of the Sudetenland", "Germany's 1939 capture of Danzig"]),
    ("What was the Munich Agreement (1938)?", "A pact allowing Hitler to annex Sudetenland", ["A 1938 pact creating a European federation", "A 1919 treaty governing Central European borders", "A secret British German protocol about Poland"]),
    ("What was the Phoney War?", "Western Front inactivity from 1939 to 1940", ["German deception before invading France in 1940", "A British propaganda campaign against Nazi Germany", "The false armistice reports in November 1918"]),
    ("What was the Maginot Line?", "French border fortifications bypassed in 1940", ["A German defensive wall facing France", "A Belgian eastern border fortification line", "A British North African tank barrier"]),
    ("What was the Miracle of Dunkirk?", "The 1940 evacuation of 330,000 Allied troops", ["A British counteroffensive that stopped German advance", "The successful RAF defence over the Channel", "A French commando operation behind German lines"]),
    ("What was the Winter War?", "The 1939 Soviet invasion of Finland", ["Germany's invasion of Norway and Denmark", "The Soviet invasion of eastern Poland", "A Scandinavian civil conflict in 1939"]),
    ("What was the 'Final Solution' (Endlösung)?", "The Nazi plan for genocide of Jews", ["A plan deporting Jews only from Germany", "A post-war proposal for German territorial reorganisation", "A Nazi propaganda label for forced emigration"]),
    ("What was the Appeasement policy?", "Conceding to Hitler's demands to avoid war", ["Germany's strategy to avoid a two-front war", "The League of Nations' principle of non-intervention", "A French policy of fortification over confrontation"]),
    ("What does Kristallnacht literally mean?", "The Night of Broken Glass", ["Night of the Long Knives", "The Night of Burning Synagogues", "The Night of Silent Screams"]),
    ("What was the Second Front demanded by Stalin in WWII?", "An Allied invasion of Western Europe", ["A US campaign to invade Japan", "The Pacific Theatre war against Japan", "A British campaign in North Africa"]),
    ("What were the Nuremberg Laws (1935)?", "Nazi laws stripping Jews of citizenship", ["Laws governing postwar war crimes trials", "Laws banning Jews from public office", "Laws authorising Jewish emigration from Germany"]),
    ("Who was Reinhard Heydrich?", "A Holocaust architect, assassinated 1942", ["The Auschwitz concentration camp commandant", "The founder of the SS", "Himmler's predecessor as Gestapo head"]),
    ("What was the Battle of Britain?", "A 1940 air campaign that the RAF won", ["A 1940 naval battle in the North Sea", "The German bombing campaign against London in 1944", "The Allied strategic bombing campaign over Germany, 1943"]),
    ("What was the Second Sino-Japanese War?", "Japan's invasion of China starting in 1937", ["A civil war within China during WWII", "A war between China and postwar Japan", "Japan's colonization of Manchuria beginning in 1931"]),
]


def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def make_questions() -> List[dict]:
    rng = random.Random(SHUFFLE_SEED)
    out: List[dict] = []
    order = 0
    for level, bank in (("easy", EASY), ("medium", MEDIUM), ("hard", HARD)):
        for text, correct, distractors in bank:
            options = [correct, *distractors]
            if len(options) != 4:
                raise ValueError(f"Question must have exactly 4 options: {text!r}")
            if len(set(options)) != 4:
                raise ValueError(f"Duplicate option in: {text!r} -> {options}")
            rng.shuffle(options)
            order += 1
            out.append({
                "text": text,
                "options": options,
                "correctIndex": options.index(correct),
                "difficulty": level,
                "level": level,
                "order": order,
                "categoryId": CATEGORY_ID,
                "explanation": f"The correct answer is {correct}.",
                "hint": f"{level.capitalize()} history question - think carefully.",
                "active": True,
                "createdBy": "seed_history_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed history trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing history Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} history questions.")
    print(f"correctIndex distribution -> A:{dist[0]}  B:{dist[1]}  C:{dist[2]}  D:{dist[3]}")
    print("difficulty -> easy:%d  medium:%d  hard:%d" % (len(EASY), len(MEDIUM), len(HARD)))

    if args.dry_run:
        for q in questions[:5]:
            print(f"  [{q['difficulty']}] {q['text']}  (answer={chr(65 + q['correctIndex'])})")
        print("Dry run - nothing written.")
        return

    cred = credentials.Certificate(args.service)
    firebase_admin.initialize_app(cred)
    db = firestore.client()

    category_ref = db.collection("Categories").document(CATEGORY_ID)
    category_ref.set({
        "name": CATEGORY_NAME,
        "active": True,
        "questionCount": len(questions),
        "updatedAt": firestore.SERVER_TIMESTAMP,
    }, merge=True)

    questions_ref = category_ref.collection("Questions")
    if args.wipe:
        deleted = 0
        for doc in questions_ref.stream():
            doc.reference.delete()
            deleted += 1
        print(f"Wiped {deleted} existing history questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} history questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()