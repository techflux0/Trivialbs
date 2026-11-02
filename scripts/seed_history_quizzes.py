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
    ("What event caused the United States to enter World War II?", "Attack on Pearl Harbor", ["Sinking of the Lusitania", "Germany declaring war on the US", "D-Day"]),
    ("When was Pearl Harbor attacked?", "December 7, 1941", ["December 7, 1942", "September 1, 1941", "January 7, 1942"]),
    ("Who was the Prime Minister of Britain during most of World War II?", "Winston Churchill", ["Neville Chamberlain", "Clement Attlee", "Anthony Eden"]),
    ("Who was the US President during most of World War II?", "Franklin D. Roosevelt", ["Harry S. Truman", "Woodrow Wilson", "Herbert Hoover"]),
    ("What was the name of the operation for the D-Day Allied invasion of Normandy?", "Operation Overlord", ["Operation Barbarossa", "Operation Market Garden", "Operation Dynamo"]),
    ("In what country did D-Day take place?", "France", ["Belgium", "Netherlands", "Italy"]),
    ("Who led Nazi Germany during World War II?", "Adolf Hitler", ["Heinrich Himmler", "Joseph Goebbels", "Hermann Göring"]),
    ("What is the term for the Nazi genocide of six million Jews during WWII?", "Holocaust", ["Apartheid", "Pogrom", "Ethnic cleansing"]),
    ("What year did the Berlin Wall fall?", "1989", ["1985", "1991", "1987"]),
    ("What year did the Soviet Union dissolve?", "1991", ["1989", "1985", "1993"]),
    ("Who led the fight against apartheid and became South Africa's president?", "Nelson Mandela", ["Desmond Tutu", "Walter Sisulu", "Oliver Tambo"]),
    ("What was the name of the South African system of racial segregation?", "Apartheid", ["Segregation", "Jim Crow", "Colonialism"]),
    ("What year did the French Revolution begin?", "1789", ["1776", "1799", "1815"]),
    ("Who was the French queen executed during the French Revolution?", "Marie Antoinette", ["Catherine de Medici", "Anne of Austria", "Josephine Bonaparte"]),
    ("Who defeated Napoleon at the Battle of Waterloo in 1815?", "Duke of Wellington", ["Lord Nelson", "Tsar Alexander", "King Frederick"]),
    ("What ancient civilization built the Great Pyramids?", "Ancient Egyptians", ["Ancient Romans", "Ancient Greeks", "Ancient Babylonians"]),
    ("What civilization built the Colosseum in Rome?", "Ancient Romans", ["Ancient Greeks", "Byzantine Empire", "Ancient Etruscans"]),
    ("Who wrote the Declaration of Independence primarily?", "Thomas Jefferson", ["Benjamin Franklin", "John Adams", "George Washington"]),
    ("In what year was the Declaration of Independence signed?", "1776", ["1774", "1778", "1781"]),
    ("What famous speech did Martin Luther King Jr. give in 1963?", "I Have a Dream", ["Letter from Birmingham Jail", "We Shall Overcome", "Beyond Vietnam"]),
    ("Who was the first African-American President of the United States?", "Barack Obama", ["Bill Clinton", "Colin Powell", "Jesse Jackson"]),
    ("What year was Barack Obama first elected President?", "2008", ["2004", "2012", "2006"]),
    ("What year did Abraham Lincoln issue the Emancipation Proclamation?", "1863", ["1861", "1865", "1859"]),
    ("Who assassinated US President Abraham Lincoln?", "John Wilkes Booth", ["Charles Guiteau", "Leon Czolgosz", "James Earl Ray"]),
    ("What disease killed an estimated one-third of Europe's population in the 14th century?", "Black Death", ["Smallpox", "Cholera", "Typhus"]),
    ("What wall symbolised the division between East and West during the Cold War?", "Berlin Wall", ["Great Wall", "Iron Curtain Wall", "Checkpoint Charlie"]),
    ("Who was the first person to fly solo non-stop across the Atlantic Ocean?", "Charles Lindbergh", ["Amelia Earhart", "Howard Hughes", "Orville Wright"]),
    ("Who were the Wright Brothers famous for?", "Achieving the first powered aeroplane flight", ["Building the first car", "Inventing the telephone", "Launching the first rocket"]),
    ("What treaty officially ended World War I?", "Treaty of Versailles", ["Treaty of Paris", "Treaty of Brest-Litovsk", "Treaty of Trianon"]),
    ("What organization was created after WWI to maintain world peace?", "League of Nations", ["United Nations", "NATO", "European Union"]),
    ("What replaced the League of Nations after World War II?", "United Nations", ["NATO", "World Bank", "European Union"]),
    ("In what year was the United Nations founded?", "1945", ["1919", "1948", "1944"]),
    ("What was the Manhattan Project?", "The US program to develop nuclear weapons during WWII", ["A plan to rebuild New York", "A code name for D-Day", "A German spy network"]),
    ("What plan helped rebuild Western Europe after World War II?", "Marshall Plan", ["Monroe Doctrine", "Truman Doctrine", "Eisenhower Doctrine"]),
    ("What famous structure was a gift from France to the USA?", "Statue of Liberty", ["Empire State Building", "Brooklyn Bridge", "Washington Monument"]),
    ("In what year was the Magna Carta signed?", "1215", ["1066", "1189", "1300"]),
    ("What famous battle was fought in England in 1066?", "Battle of Hastings", ["Battle of Agincourt", "Battle of Waterloo", "Battle of Bosworth"]),
    ("Who led the Norman Conquest of England in 1066?", "William the Conqueror", ["King Harold", "Richard the Lionheart", "Henry II"]),
    ("In what year did Columbus first reach the Americas?", "1492", ["1488", "1498", "1502"]),
    ("Who was Christopher Columbus sailing for when he reached the Americas?", "Spain", ["Portugal", "England", "Italy"]),
    ("Who was the first to circumnavigate the globe?", "Ferdinand Magellan's expedition", ["Christopher Columbus", "Francis Drake", "Vasco da Gama"]),
    ("What famous Greek philosopher was forced to drink hemlock?", "Socrates", ["Plato", "Aristotle", "Pythagoras"]),
    ("Who tutored Alexander the Great?", "Aristotle", ["Plato", "Socrates", "Diogenes"]),
    ("What empire was ruled by Julius Caesar?", "Roman Empire", ["Greek Empire", "Ottoman Empire", "Byzantine Empire"]),
    ("Who assassinated Julius Caesar?", "A group of Roman senators led by Brutus and Cassius", ["Mark Antony", "Pompey", "Octavian"]),
    ("What island was Napoleon exiled to after his final defeat?", "Saint Helena", ["Elba", "Corsica", "Malta"]),
    ("What island was Napoleon born on?", "Corsica", ["Elba", "Saint Helena", "Sicily"]),
    ("What was the name of the US Civil War battle with the most casualties?", "Battle of Gettysburg", ["Battle of Antietam", "Battle of Bull Run", "Battle of Chickamauga"]),
    ("What year did the American Civil War begin?", "1861", ["1858", "1865", "1863"]),
    ("What year did the American Civil War end?", "1865", ["1863", "1867", "1860"]),
    ("Who was the US president during the Civil War?", "Abraham Lincoln", ["Ulysses S. Grant", "Andrew Johnson", "James Buchanan"]),
    ("What year did the Great Depression begin?", "1929", ["1927", "1931", "1933"]),
    ("Who was the leader of China's Communist revolution?", "Mao Zedong", ["Zhou Enlai", "Deng Xiaoping", "Chiang Kai-shek"]),
    ("What year did the People's Republic of China be founded?", "1949", ["1945", "1950", "1948"]),
    ("Who led the Indian independence movement against British rule?", "Mahatma Gandhi", ["Jawaharlal Nehru", "Subhas Chandra Bose", "B.R. Ambedkar"]),
    ("In what year did India gain independence from Britain?", "1947", ["1945", "1950", "1944"]),
    ("What year did the Russian Revolution occur?", "1917", ["1905", "1914", "1920"]),
    ("Who led the Bolshevik Revolution in Russia?", "Vladimir Lenin", ["Leon Trotsky", "Joseph Stalin", "Karl Marx"]),
    ("What was the name of the German invasion of the Soviet Union in 1941?", "Operation Barbarossa", ["Operation Overlord", "Operation Sea Lion", "Operation Typhoon"]),
    ("What year did the Korean War begin?", "1950", ["1945", "1953", "1948"]),
    ("What year did the Vietnam War end?", "1975", ["1973", "1970", "1977"]),
    ("What assassination triggered World War I?", "Assassination of Archduke Franz Ferdinand", ["Assassination of Tsar Nicholas II", "Assassination of the French President", "Assassination of the British King"]),
    ("Where was Archduke Franz Ferdinand assassinated?", "Sarajevo", ["Vienna", "Berlin", "Prague"]),
    ("What country was the first to give women the right to vote (1893)?", "New Zealand", ["Australia", "Finland", "USA"]),
    ("In what year did women in the USA gain the right to vote?", "1920", ["1918", "1915", "1924"]),
    ("What was the Cold War?", "A period of geopolitical tension between the USA and USSR", ["A war fought in Arctic regions", "A trade war between Europe and Asia", "A nuclear war simulation"]),
    ("What year did the Cold War begin (approximately)?", "1947", ["1945", "1950", "1953"]),
    ("What was the Cuban Missile Crisis?", "A 1962 standoff over Soviet missiles in Cuba", ["A Cuban revolution against Spain", "A US invasion of Cuba", "A naval battle near Cuba"]),
    ("What year was the Cuban Missile Crisis?", "1962", ["1960", "1965", "1958"]),
    ("Who was the Soviet leader during the Cuban Missile Crisis?", "Nikita Khrushchev", ["Joseph Stalin", "Leonid Brezhnev", "Mikhail Gorbachev"]),
    ("Who was US President during the Cuban Missile Crisis?", "John F. Kennedy", ["Dwight D. Eisenhower", "Lyndon B. Johnson", "Richard Nixon"]),
    ("Who was the first US President to be assassinated?", "Abraham Lincoln", ["James A. Garfield", "William McKinley", "John F. Kennedy"]),
    ("Who assassinated John F. Kennedy?", "Lee Harvey Oswald", ["Jack Ruby", "John Wilkes Booth", "James Earl Ray"]),
    ("What year was JFK assassinated?", "1963", ["1961", "1965", "1960"]),
    ("What city was JFK assassinated in?", "Dallas, Texas", ["Washington D.C.", "New York", "Chicago"]),
    ("Who assassinated Martin Luther King Jr.?", "James Earl Ray", ["Lee Harvey Oswald", "John Wilkes Booth", "Sirhan Sirhan"]),
    ("What famous wall was built in China to protect against invasions?", "The Great Wall", ["Hadrian's Wall", "The Maginot Line", "The Berlin Wall"]),
    ("What empire did Genghis Khan found?", "Mongol Empire", ["Ottoman Empire", "Chinese Empire", "Timurid Empire"]),
    ("What ancient wonder is still standing today?", "Great Pyramid of Giza", ["Hanging Gardens of Babylon", "Colossus of Rhodes", "Lighthouse of Alexandria"]),
    ("What event started the stock market crash of 1929?", "Black Tuesday on the New York Stock Exchange", ["Bank failures in Germany", "US government default", "UK leaving the gold standard"]),
    ("What country dropped atomic bombs on Japan in 1945?", "United States", ["Britain", "Soviet Union", "China"]),
    ("What Japanese city was hit by the first atomic bomb?", "Hiroshima", ["Nagasaki", "Tokyo", "Osaka"]),
    ("What is the Silk Road?", "Ancient trade routes connecting China to the Mediterranean", ["A British colonial rail line", "A route through the Sahara", "A Roman road network"]),
    ("Who was the first woman to win a Nobel Prize?", "Marie Curie", ["Florence Nightingale", "Harriet Beecher Stowe", "Amelia Earhart"]),
    ("What was the name of the Nazi concentration camp that became most famous?", "Auschwitz", ["Dachau", "Treblinka", "Bergen-Belsen"]),
    ("What ancient city was famously destroyed by the eruption of Mount Vesuvius?", "Pompeii", ["Herculaneum", "Rome", "Carthage"]),
    ("What empire ruled most of the Middle East and North Africa for centuries until WWI?", "Ottoman Empire", ["Byzantine Empire", "Mongol Empire", "Safavid Empire"]),
    ("When did the Ottoman Empire officially end?", "1922", ["1918", "1919", "1924"]),
    ("What was the Boston Tea Party?", "A 1773 colonial protest where American colonists dumped British tea into Boston Harbor to oppose taxation", ["A British diplomatic meeting in Boston", "The first US Congress meeting", "A revolutionary war sea battle"]),
    ("What year did the American War of Independence officially end?", "1783", ["1776", "1781", "1787"]),
    ("Who was Margaret Thatcher?", "The first female British Prime Minister, serving from 1979 to 1990", ["A British queen who ruled during WWII", "A wartime leader against Nazi Germany", "A Labour Party reformer"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("Who was the first Emperor of China?", "Qin Shi Huang", ["Han Gaozu", "Emperor Wu", "Liu Bang"]),
    ("What dynasty was Qin Shi Huang the founder of?", "Qin Dynasty", ["Han Dynasty", "Tang Dynasty", "Zhou Dynasty"]),
    ("Who founded the Roman Republic?", "No single founder — established 509 BC after expelling the last king", ["Romulus", "Julius Caesar", "Augustus"]),
    ("In what year was the Roman Empire officially divided into East and West?", "395 AD", ["330 AD", "476 AD", "410 AD"]),
    ("In what year did the Western Roman Empire fall?", "476 AD", ["410 AD", "395 AD", "527 AD"]),
    ("What Byzantine Emperor reconquered much of the old Western Roman territories?", "Justinian I", ["Constantine I", "Theodosius", "Heraclius"]),
    ("Who was Cleopatra VII?", "The last active ruler of the Ptolemaic Kingdom of Egypt", ["A Roman empress", "A Greek philosopher queen", "A Nubian warrior queen"]),
    ("Who was Cleopatra's most famous Roman ally and lover?", "Mark Antony", ["Julius Caesar", "Augustus", "Pompey"]),
    ("What battle in 31 BC ended the Roman civil war and made Octavian supreme ruler?", "Battle of Actium", ["Battle of Philippi", "Battle of Pharsalus", "Battle of Zama"]),
    ("What was the name given to Octavian after he became Rome's first emperor?", "Augustus", ["Caesar", "Princeps", "Imperator"]),
    ("What Persian king invaded Greece in 480 BC?", "Xerxes I", ["Darius I", "Artaxerxes", "Cyrus the Great"]),
    ("What Greek victory ended the Persian invasion in 480-479 BC?", "Battle of Salamis and Plataea", ["Battle of Marathon", "Battle of Thermopylae", "Battle of Mycale"]),
    ("What famous battle saw Alexander the Great defeat Darius III finally?", "Battle of Gaugamela", ["Battle of Issus", "Battle of Granicus", "Battle of Hydaspes"]),
    ("In what year did Alexander the Great die?", "323 BC", ["326 BC", "320 BC", "315 BC"]),
    ("What civilization produced the Code of Hammurabi?", "Babylonian", ["Sumerian", "Assyrian", "Egyptian"]),
    ("What does the Code of Hammurabi represent?", "One of the earliest legal codes, with 282 laws", ["A military strategy manual", "An ancient religious text", "A trade agreement"]),
    ("Who was Charlemagne?", "King of the Franks who united much of Western Europe around 800 AD", ["A Byzantine emperor", "A Viking leader", "A Holy Roman Emperor who fought Islam"]),
    ("In what year was Charlemagne crowned Emperor of the Romans?", "800 AD", ["768 AD", "814 AD", "792 AD"]),
    ("What was the Feudal System?", "A medieval social hierarchy of lords, knights, and serfs based on land", ["A Roman tax system", "A Greek democratic structure", "A Byzantine trade network"]),
    ("What was the Black Death caused by?", "Yersinia pestis bacteria spread by fleas on rats", ["A virus spread through the air", "Polluted water sources", "A fungal contamination of grain"]),
    ("What year did the Black Death reach Europe?", "1347", ["1300", "1350", "1400"]),
    ("How many Crusades are generally recognized as major?", "Nine", ["Three", "Seven", "Twelve"]),
    ("Who called for the First Crusade in 1095?", "Pope Urban II", ["Pope Gregory VII", "Pope Clement V", "Pope Innocent III"]),
    ("What city were the Crusades primarily aimed at capturing?", "Jerusalem", ["Constantinople", "Damascus", "Antioch"]),
    ("Who was Joan of Arc?", "A French military leader who claimed divine guidance during the Hundred Years War", ["A French queen", "An English spy", "A nun who reformed the Church"]),
    ("In what year was Joan of Arc burned at the stake?", "1431", ["1419", "1453", "1428"]),
    ("What were the Hundred Years War years approximately?", "1337-1453", ["1299-1399", "1400-1500", "1350-1450"]),
    ("What invention by Gutenberg transformed literacy and information?", "Printing press with movable type", ["Paper", "Woodblock printing", "The ballpoint pen"]),
    ("In what year did Gutenberg produce the first printed Bible?", "1455", ["1440", "1480", "1500"]),
    ("What was the Protestant Reformation?", "A 16th-century religious movement challenging Catholic Church authority", ["A Catholic mission to convert pagans", "A political revolution against the Pope", "A Renaissance art movement"]),
    ("Who started the Protestant Reformation by nailing theses to a church door?", "Martin Luther", ["John Calvin", "John Wycliffe", "Jan Hus"]),
    ("In what year did Luther post his 95 Theses?", "1517", ["1509", "1521", "1530"]),
    ("What was the Spanish Inquisition?", "A tribunal established in 1478 to enforce Catholic orthodoxy in Spain", ["A Spanish military campaign against the Moors", "A campaign to colonize the Americas", "A movement to expel Jews from Europe"]),
    ("Who was the first Mughal Emperor of India?", "Babur", ["Akbar", "Aurangzeb", "Humayun"]),
    ("Who was the most celebrated Mughal emperor, known for religious tolerance?", "Akbar", ["Babur", "Shah Jahan", "Aurangzeb"]),
    ("Who built the Taj Mahal?", "Shah Jahan", ["Akbar", "Babur", "Aurangzeb"]),
    ("What was the Meiji Restoration?", "Japan's 1868 shift from feudal shogunate to modern imperial rule", ["Japan's surrender in WWII", "A religious revolution in Japan", "Japan's first democratic election"]),
    ("What year did the Meiji Restoration occur?", "1868", ["1854", "1889", "1900"]),
    ("Who signed the Emancipation Proclamation?", "Abraham Lincoln", ["Ulysses S. Grant", "William Seward", "Frederick Douglass"]),
    ("What was the Reconstruction era?", "The post-Civil War period rebuilding the South and integrating freed slaves", ["The period building railroads across the USA", "The rebuilding of Washington after the War of 1812", "The economic recovery after the Great Depression"]),
    ("Who was the first US President to be impeached?", "Andrew Johnson", ["Bill Clinton", "Richard Nixon", "Donald Trump"]),
    ("What was the Monroe Doctrine?", "An 1823 US policy opposing European colonialism in the Americas", ["A plan to expand US territory westward", "A trade agreement with Britain", "A policy of US isolationism from Europe"]),
    ("What was the Mexican-American War (1846-1848) fought over?", "Texas annexation and disputed southwestern territory", ["Control of the Mississippi River", "US invasion of Mexico City only", "Slavery in newly acquired territories"]),
    ("What was the Opium War in China?", "A conflict (1839-1842) forcing China to open trade to Britain after opium trade disputes", ["A Chinese war against opium dealers", "A civil war inside China", "A Mongol invasion of China"]),
    ("What was the Scramble for Africa?", "The rapid colonization of Africa by European powers from 1881-1914", ["African tribal wars over land", "A mining rush for African gold", "A slave trade competition"]),
    ("What conference divided Africa among European powers in 1884-85?", "Berlin Conference", ["Congress of Vienna", "Treaty of Paris", "Geneva Convention"]),
    ("What was the Boer War?", "A conflict between the British Empire and Boer republics in South Africa (1899-1902)", ["A war between Zulus and British in Natal", "A slave rebellion in South Africa", "A Dutch colonial war in Indonesia"]),
    ("Who was the first Prime Minister of Australia?", "Edmund Barton", ["Alfred Deakin", "John Curtin", "Robert Menzies"]),
    ("What year did Australia federate as a nation?", "1901", ["1888", "1910", "1899"]),
    ("What was the Gallipoli Campaign?", "A WWI Allied attempt to capture the Ottoman Dardanelles that failed with huge losses", ["A French campaign to capture Istanbul", "A British invasion of Egypt", "A German offensive in the Middle East"]),
    ("What was the Battle of the Somme?", "A 1916 WWI battle with over one million casualties", ["A WWI naval battle in the North Sea", "A German spring offensive in 1918", "A WWI battle in the Middle East"]),
    ("What was the Schlieffen Plan?", "Germany's WWI strategy to quickly defeat France through Belgium, then face Russia", ["A plan to invade Britain by sea", "A German naval blockade of Britain", "A defensive plan for the Western Front"]),
    ("What was the Bolshevik Revolution of 1917?", "The seizure of power by Lenin's Bolshevik party overthrowing the provisional government", ["The overthrow of Tsar Nicholas II in February 1917", "A peasant revolt across all of Russia", "A military coup against the Bolsheviks"]),
    ("When was Tsar Nicholas II abdicated?", "March 1917", ["November 1917", "February 1918", "January 1917"]),
    ("What was the Weimar Republic?", "Germany's democratic republic between WWI and Hitler's rise (1919-1933)", ["The German Empire under Kaiser Wilhelm", "A republic in Austria", "Post-WWII West Germany"]),
    ("What was hyperinflation in Weimar Germany?", "Extreme price rises in 1923 making currency worthless", ["Overproduction of steel", "Trade surplus causing imbalances", "Government overspending on welfare"]),
    ("What was the Spanish Civil War (1936-1939)?", "A conflict between the Republican government and Nationalist rebels led by Franco", ["A war between Spain and Portugal", "A revolt against the Spanish monarchy", "A revolution followed by counter-revolution"]),
    ("Who won the Spanish Civil War?", "Francisco Franco and the Nationalists", ["The Republicans", "The Communists", "The Anarchists"]),
    ("What was the Night of the Long Knives?", "A 1934 purge in which Hitler eliminated political rivals within the Nazi party", ["The night WWI ended", "A mass pogrom against Jews", "The Nazi seizure of the German parliament"]),
    ("What was Kristallnacht?", "A November 1938 Nazi pogrom against Jews across Germany and Austria", ["The night the Berlin Wall fell", "A fire set in the German parliament", "A WWI battle"]),
    ("What was the Lend-Lease Act?", "A US program supplying Allied nations with war materials before the US entered WWII", ["A law lending money to bankrupt European nations", "A plan to rebuild Europe after WWII", "A program to recruit European soldiers"]),
    ("What was Operation Market Garden?", "A 1944 Allied airborne operation in the Netherlands that failed", ["The D-Day Normandy landings", "The Allied crossing of the Rhine", "The liberation of Paris"]),
    ("What was the Battle of Stalingrad?", "A turning point of WWII on the Eastern Front where Germany was defeated by the USSR", ["The German siege of Moscow", "Germany's first major defeat in North Africa", "The Soviet capture of Berlin"]),
    ("What was the Nuremberg Trials?", "War crimes trials of Nazi leaders held after WWII", ["A series of WWI peace negotiations", "Trials of communist spies in the USA", "Trials of Japanese war criminals"]),
    ("What was the Iron Curtain?", "The political and military division between communist Eastern Europe and the democratic West", ["A literal fortified barrier in Germany", "A Soviet missile defense system", "A naval blockade in the Baltic Sea"]),
    ("Who coined the phrase 'Iron Curtain'?", "Winston Churchill", ["Harry S. Truman", "Joseph Stalin", "George Marshall"]),
    ("What was the Truman Doctrine?", "A 1947 US policy to support nations resisting communism", ["A plan to rebuild Europe", "A nuclear deterrence strategy", "A policy to contain Japan"]),
    ("What was the Korean War (1950-1953)?", "A conflict between US-led UN forces and North Korea/China", ["A civil war in Korea alone", "A war between Japan and Korea", "A Soviet invasion of Korea"]),
    ("What was the Bay of Pigs Invasion?", "A 1961 failed US-backed attempt to overthrow Cuba's Castro", ["A Soviet naval incursion near Florida", "Cuba's attempt to invade the USA", "The US blockade of Cuba in 1962"]),
    ("What was the Prague Spring?", "A 1968 Czechoslovak attempt to liberalise communism that was crushed by the USSR", ["A Czech revolution against Germany in 1945", "A Soviet-sponsored reform in Eastern Europe", "A student movement in Poland"]),
    ("What was the Cultural Revolution in China?", "Mao Zedong's 1966-1976 campaign to purge capitalist and traditional elements", ["A Chinese artistic golden age", "Deng Xiaoping's economic reforms", "China's adoption of Western culture"]),
    ("What was the Tiananmen Square massacre?", "The 1989 violent crackdown by Chinese military on pro-democracy protesters", ["A peaceful democratic transition in China", "A protest that successfully toppled the Chinese government", "A Taiwanese independence rally"]),
    ("Who was Mikhail Gorbachev?", "Soviet leader whose reforms (glasnost, perestroika) led to the USSR's dissolution", ["The last Tsar of Russia", "A Soviet leader who expanded the Cold War", "The first leader of post-Soviet Russia"]),
    ("What were glasnost and perestroika?", "Gorbachev's policies of openness and economic restructuring in the USSR", ["Soviet nuclear deterrence strategies", "Cold War spy programs", "Policies to expand the Warsaw Pact"]),
    ("What was the Gulf War (1990-1991)?", "A US-led coalition war to expel Iraq from Kuwait", ["Iraq's war against Iran", "A war between Saudi Arabia and Yemen", "The US invasion of Afghanistan"]),
    ("Who ordered the invasion of Kuwait in 1990?", "Saddam Hussein", ["Muammar Gaddafi", "Ayatollah Khomeini", "King Hussein"]),
    ("What was the Rwandan Genocide?", "A 1994 mass killing of Tutsi by Hutu in Rwanda, killing around 800,000", ["A civil war ending colonialism in Rwanda", "A famine that caused mass starvation", "A rebellion against Belgian colonialism"]),
    ("What year did apartheid officially end in South Africa?", "1994", ["1990", "1996", "1992"]),
    ("What was the Kyoto Protocol?", "A 1997 international treaty on reducing greenhouse gas emissions", ["A trade agreement between Pacific nations", "A nuclear non-proliferation treaty", "A UN declaration on human rights"]),
    ("What attacks on the US occurred on September 11, 2001?", "Al-Qaeda hijacked planes and attacked the World Trade Center and Pentagon", ["Iraq bombed US military bases", "Taliban attacked US embassies", "North Korea launched missiles"]),
    ("What was the Arab Spring?", "A wave of pro-democracy protests across the Arab world from 2010-2012", ["An economic boom in the Middle East", "A religious revival across North Africa", "An Israeli-Palestinian peace process"]),
    ("What was the Partition of India in 1947?", "The division of British India into independent India and Pakistan", ["India's internal division into states", "The separation of Bangladesh from India", "The division of Kashmir between India and China"]),
    ("Who was the first Prime Minister of India?", "Jawaharlal Nehru", ["Mahatma Gandhi", "Vallabhbhai Patel", "B.R. Ambedkar"]),
    ("What was the Great Leap Forward?", "Mao's 1958-1962 campaign that caused a famine killing tens of millions", ["China's economic miracle in the 1980s", "A Chinese military campaign against Taiwan", "Deng Xiaoping's market reforms"]),
    ("What was the Iran-Iraq War?", "An 8-year war from 1980-1988 between Iran and Iraq", ["A US war against Iraq in the 1980s", "A war between Iran and Saudi Arabia", "Iraq's invasion of Kuwait"]),
    ("What was the Suez Crisis?", "A 1956 conflict when Egypt nationalized the Suez Canal, prompting British-French-Israeli intervention", ["A WWI battle over the Suez Canal", "A 1967 Arab-Israeli war", "A Cold War confrontation between the US and USSR"]),
    ("What was the Berlin Airlift?", "A 1948-49 Western effort supplying West Berlin by air during the Soviet blockade", ["A Soviet airdrop to West Berlin", "An Allied bombing campaign on Berlin", "A US evacuation of Berlin in 1948"]),
    ("What was the Warsaw Pact?", "A military alliance of Soviet-led Eastern European states (1955-1991)", ["A peace treaty after WWII", "A trade agreement among communist nations", "A nuclear arms control treaty"]),
    ("What was NATO?", "The North Atlantic Treaty Organization, a military alliance formed in 1949", ["A UN peacekeeping body", "A post-WWII economic recovery plan", "A Cold War nuclear agreement"]),
    ("Who was Che Guevara?", "An Argentine Marxist revolutionary who fought alongside Castro in Cuba and later in Congo and Bolivia", ["Cuba's first leader after the revolution", "A Colombian communist guerrilla", "A Soviet-backed rebel in Angola"]),
    ("What was SALT I?", "The 1972 Strategic Arms Limitation Treaty between the US and USSR limiting nuclear missile launchers", ["A 1945 nuclear non-proliferation treaty", "A 1970s trade deal between superpowers", "A UN arms inspection protocol"]),
    ("What was the Gulf of Tonkin incident?", "A 1964 alleged attack on US Navy ships used to justify escalating US involvement in Vietnam", ["The first US military combat in Vietnam", "A major battle in the Gulf of Tonkin in 1965", "A peace negotiation that failed in 1964"]),
    ("What is the 38th Parallel significance in Korean history?", "The demilitarized zone dividing North and South Korea, roughly along the pre-war border", ["The front line where the US first engaged North Korea", "A UN-mandated ceasefire line from 1951", "A line drawn by Japan during its occupation"]),
    ("What was the Domino Theory?", "The Cold War belief that if one country fell to communism, neighbouring countries would follow", ["A nuclear deterrence theory", "An economic model for trade relationships", "A CIA doctrine for covert operations"]),
    ("What was Mao Zedong's Long March (1934-35)?", "A 8,000-mile retreat by Communist forces that became a founding myth of the People's Republic", ["Mao's victory march after defeating the Nationalists", "A propaganda campaign for the Cultural Revolution", "China's border patrol along the Soviet Union"]),
    ("What was the Bantustan system under apartheid?", "Designated 'homelands' stripping Black South Africans of citizenship and forcing them into rural reserves", ["A system of pass laws for urban workers", "Separate educational institutions under apartheid", "A system of Black-only trade unions"]),
    ("What is the ANC?", "The African National Congress — the anti-apartheid political movement led by Nelson Mandela", ["The African National Coalition against colonialism", "A workers' union in South Africa", "A liberation army funded by the Soviet Union"]),
    ("What were the Camp David Accords?", "1978 peace agreements between Egypt and Israel brokered by US President Jimmy Carter", ["A 1967 ceasefire after the Six-Day War", "A 1973 ceasefire after the Yom Kippur War", "A 1979 peace treaty between Israel and Jordan"]),
    ("What was the Yom Kippur War?", "The 1973 Arab-Israeli war launched by Egypt and Syria on the Jewish holiday of Yom Kippur", ["The 1967 Six-Day War", "The 1948 Arab-Israeli War of Independence", "The 1956 Suez Crisis"]),
    ("What was the Six-Day War?", "The 1967 war where Israel captured the Sinai, Gaza, West Bank, and Golan Heights in six days", ["A 1948 war for Israeli independence", "A 1973 surprise Arab attack on Israel", "A 1956 conflict over the Suez Canal"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is historiography?", "The study of how history is written and interpreted over time", ["The recording of events as they happen", "The practice of preserving ancient artefacts", "The science of dating ancient objects"]),
    ("What is the Annales school of history?", "A French school emphasising social, economic, and geographic forces over political events", ["A school of diplomatic history", "A German approach to military history", "A British empiricist approach to primary sources"]),
    ("Who founded the Annales school?", "Marc Bloch and Lucien Febvre", ["Fernand Braudel", "Jules Michelet", "Ernst Curtius"]),
    ("What is 'primary source' in historical research?", "An original document or artefact from the period being studied", ["A secondary analysis of historical events", "A textbook summary of events", "The most important source for a topic"]),
    ("What is the 'longue durée' concept in history?", "The long-term structural forces shaping history, emphasised by Fernand Braudel", ["A French term for short-term historical events", "A method of oral history collection", "A calendar system used in medieval France"]),
    ("What was the Peloponnesian War?", "A war between Athens and Sparta (431-404 BC) recorded by Thucydides", ["A Persian invasion of Greece", "A war between Macedonia and Athens", "A Greek civil war ending democracy"]),
    ("Who wrote 'The History of the Peloponnesian War'?", "Thucydides", ["Herodotus", "Xenophon", "Polybius"]),
    ("Who is called the 'Father of History'?", "Herodotus", ["Thucydides", "Xenophon", "Polybius"]),
    ("What is the Rosetta Stone?", "A stone stele with the same decree in three scripts, key to deciphering hieroglyphics", ["The founding stone of Rome", "An ancient Greek treaty stone", "The cornerstone of the Parthenon"]),
    ("Who deciphered the Rosetta Stone?", "Jean-François Champollion", ["Thomas Young", "Howard Carter", "Giovanni Belzoni"]),
    ("What was the Punic Wars between Rome and Carthage?", "Three wars (264-146 BC) ending in Rome's total destruction of Carthage", ["A single decisive war in 146 BC", "Wars between Rome and North Africa broadly", "Conflicts over control of Greece"]),
    ("Who was Hannibal Barca?", "A Carthaginian general who famously crossed the Alps with elephants to attack Rome", ["A Roman dictator", "A Greek general who fought Persia", "A Macedonian admiral"]),
    ("What was the Pax Romana?", "A roughly 200-year period of relative peace across the Roman Empire (27 BC - 180 AD)", ["A Roman peace treaty with Carthage", "The reign of Augustus Caesar only", "Rome's occupation of Britannia"]),
    ("What was the Edict of Milan?", "A 313 AD proclamation by Constantine granting religious tolerance, including Christianity", ["A law banning gladiatorial games", "A tax code issued by Diocletian", "A decree reuniting the Eastern and Western Empires"]),
    ("What was the Schism of 1054?", "The permanent split between the Roman Catholic and Eastern Orthodox churches", ["The Reformation breaking from Rome", "The division of the Holy Roman Empire", "A split within the Eastern Orthodox Church"]),
    ("What was the Investiture Controversy?", "A medieval conflict between Popes and Holy Roman Emperors over appointing church officials", ["A dispute over Bible translation", "A conflict over Crusade leadership", "A tax dispute between kings and bishops"]),
    ("What was the Peace of Westphalia (1648)?", "A set of treaties ending the Thirty Years War and establishing the modern state system", ["A treaty ending the Hundred Years War", "A peace between Spain and Portugal", "A settlement ending the English Civil War"]),
    ("What was the Thirty Years War?", "A 1618-1648 war fought mainly in the Holy Roman Empire with religious and political dimensions", ["A conflict between France and England", "A series of English civil wars", "A war between Spain and the Netherlands only"]),
    ("What was the English Civil War?", "A conflict (1642-1651) between Parliamentarians and Royalists supporting King Charles I", ["A war between England and Scotland", "A war between Protestants and Catholics", "A revolution ending the Tudor dynasty"]),
    ("Who led the Parliamentarians in the English Civil War?", "Oliver Cromwell", ["Thomas Fairfax", "John Pym", "Robert Blake"]),
    ("What was the Glorious Revolution of 1688?", "The overthrow of King James II and installation of William III without major bloodshed", ["The English Civil War of 1642", "The execution of Charles I", "The formation of the United Kingdom"]),
    ("What was the Congress of Vienna (1814-1815)?", "A conference redrawing the map of Europe after the Napoleonic Wars", ["A treaty ending WWI", "A meeting forming the first League of Nations", "A congress settling the American Revolutionary War"]),
    ("What was Romanticism as a historical movement?", "A 19th-century artistic and intellectual reaction against Enlightenment rationalism", ["A social movement promoting romantic relationships", "A Catholic religious revival", "A scientific revolution"]),
    ("What was the Enlightenment?", "An 18th-century intellectual movement emphasising reason, science, and individual rights", ["A Renaissance artistic movement", "A Protestant religious reform", "A French revolutionary political party"]),
    ("Who wrote 'The Social Contract'?", "Jean-Jacques Rousseau", ["John Locke", "Thomas Hobbes", "Voltaire"]),
    ("Who wrote 'Leviathan', arguing for strong central authority?", "Thomas Hobbes", ["John Locke", "Jean-Jacques Rousseau", "Montesquieu"]),
    ("Who developed the concept of separation of powers?", "Montesquieu", ["Voltaire", "Rousseau", "John Locke"]),
    ("What was the Second Great Awakening?", "A Protestant revival movement in the early 19th century USA", ["A 17th-century Puritan migration", "A Catholic mission in Latin America", "A Buddhist revival in Asia"]),
    ("What was the Concert of Europe?", "A system of great power cooperation to maintain European stability after 1815", ["A musical movement in 19th-century Europe", "A military alliance replacing the League of Nations", "A trade agreement among European nations"]),
    ("What was the Revolutions of 1848?", "A wave of liberal and nationalist revolutions across Europe", ["Only the French Revolution of 1848", "Socialist revolutions inspired by Marx", "Revolutions caused solely by the 1847 famine"]),
    ("What was the Unification of Italy?", "The Risorgimento process creating the Kingdom of Italy in 1861", ["Italy's unification under Rome in ancient times", "Mussolini's consolidation of Italian regions", "The founding of the Roman Republic in 1849"]),
    ("Who is called the 'Father of the Italian Unification'?", "Camillo di Cavour", ["Giuseppe Garibaldi", "Victor Emmanuel II", "Giuseppe Mazzini"]),
    ("What was the Unification of Germany?", "Otto von Bismarck's creation of the German Empire in 1871 after wars with Denmark, Austria, and France", ["Napoleon's confederation of German states", "The Holy Roman Empire's consolidation", "The Weimar Republic's founding"]),
    ("What is Social Darwinism?", "The application of Darwin's ideas to human society, used to justify imperialism and racism", ["Darwin's own view of human social evolution", "A British policy of eugenics", "A German philosophical movement"]),
    ("What was the Sykes-Picot Agreement?", "A 1916 secret Anglo-French deal dividing the Middle East after WWI", ["A 1919 treaty redrawing borders in the Middle East", "A WWI alliance between Britain and France", "A 1920 mandate system established by the League of Nations"]),
    ("What was the Balfour Declaration?", "A 1917 British letter supporting a Jewish homeland in Palestine", ["A 1919 peace settlement for the Ottoman Empire", "A 1948 UN declaration founding Israel", "A British policy of Arab self-determination"]),
    ("What was the Easter Rising of 1916?", "An Irish republican insurrection against British rule during WWI", ["A religious revolt in Ireland in 1916", "The founding of the Irish Republic", "A Protestant rebellion in Northern Ireland"]),
    ("What was the Partition of Ireland?", "The 1921 division into the Irish Free State and Northern Ireland", ["The division of all of Ireland equally", "The union of Ireland and Scotland", "The independence of both Irelands simultaneously"]),
    ("What was the Great Famine in Ireland?", "A 1845-1852 famine caused by potato blight killing over one million", ["A 1900s famine caused by drought", "An 18th-century food shortage caused by war", "A famine in Scotland affecting Irish immigrants"]),
    ("What was the Scramble for Africa's approximate period?", "1881-1914", ["1820-1870", "1850-1900", "1900-1945"]),
    ("What was the Haitian Revolution (1791-1804)?", "The only successful slave revolt in history, creating Haiti, the first Black republic", ["A revolution against Spanish colonialism", "A French-backed takeover of the island", "A British attempt to seize Saint-Domingue"]),
    ("Who led the Haitian Revolution?", "Toussaint Louverture and Jean-Jacques Dessalines", ["Simón Bolívar", "Napoleon Bonaparte", "François Mackandal"]),
    ("What was the Mesoamerican civilization known for its complex calendar and astronomy?", "Maya civilization", ["Aztec civilization", "Olmec civilization", "Inca civilization"]),
    ("What was the capital city of the Aztec Empire?", "Tenochtitlan", ["Chichen Itza", "Tikal", "Cuzco"]),
    ("Who conquered the Aztec Empire for Spain?", "Hernán Cortés", ["Francisco Pizarro", "Hernando de Soto", "Vasco Núñez de Balboa"]),
    ("Who conquered the Inca Empire for Spain?", "Francisco Pizarro", ["Hernán Cortés", "Hernando de Soto", "Pedro de Alvarado"]),
    ("What was the Columbian Exchange?", "The transfer of plants, animals, culture, and diseases between the Americas and the Old World after 1492", ["Columbus's trade agreements with native peoples", "A Spanish colonial tax system", "The exchange of prisoners between Spain and native rulers"]),
    ("What was the Triangular Trade?", "A trade network linking Europe, Africa, and the Americas through the slave trade and goods", ["A trade route between India, Arabia, and Europe", "A three-way alliance between Spain, Portugal, and England", "A trade system inside Africa"]),
    ("What was the Battle of Lepanto (1571)?", "A naval battle where the Holy League defeated the Ottoman fleet", ["A battle that ended the Crusades", "The first major Ottoman victory over Europe", "A battle in the Caribbean between Spain and England"]),
    ("What was the Seven Years War (1756-1763)?", "A global conflict involving all major European powers, often called the first world war", ["A war between Prussia and Austria only", "A colonial war in the Americas only", "A religious war in central Europe"]),
    ("What was the outcome of the Seven Years War for Britain?", "Britain gained dominance in North America and India", ["Britain lost its American colonies", "Britain and France partitioned Europe", "Britain withdrew from colonial competition"]),
    ("What was the Congress of Vienna's main purpose?", "To redraw Europe's map and prevent future revolutions and wars after Napoleon", ["To establish the first European Union", "To divide Napoleon's conquests among the victors", "To create a democratic Europe"]),
    ("What was the Crimean War?", "An 1853-1856 war in which Britain, France, and Ottoman Empire fought Russia", ["A WWI Eastern Front campaign", "A Russo-Japanese war", "A civil war inside the Russian Empire"]),
    ("What was Florence Nightingale's significance in the Crimean War?", "She reformed nursing and sanitation in military hospitals, drastically reducing deaths", ["She negotiated a peace treaty", "She led cavalry charges", "She invented modern surgery"]),
    ("What was the Opium Wars' long-term impact on China?", "A century of humiliation, unequal treaties, and loss of sovereignty to Western powers", ["Chinese modernisation and industrialisation", "China becoming a Western colony", "A Chinese victory reversing in the 1860s"]),
    ("What were the Unequal Treaties in Chinese history?", "A series of agreements imposed on China after military defeats, granting foreigners privileges", ["Trade agreements negotiated between equals", "Treaties the Chinese imposed on their neighbours", "Agreements Japan forced on China in WWII"]),
    ("What was the Taiping Rebellion?", "A massive Chinese civil war (1850-1864) killing an estimated 20-30 million people", ["A Japanese invasion of China", "An anti-colonial uprising against Britain", "A Mongol invasion of southern China"]),
    ("Who was Otto von Bismarck?", "The Prussian Chancellor who unified Germany through 'blood and iron' politics", ["A German general in WWI", "The founder of the Weimar Republic", "A philosopher who inspired German nationalism"]),
    ("What is 'Realpolitik'?", "Politics based on practical considerations rather than moral or ideological goals", ["A German form of democracy", "A Marxist economic policy", "A diplomatic method using idealism"]),
    ("What was the Dreyfus Affair?", "A French scandal in which a Jewish army officer was falsely convicted of treason", ["A German spy scandal in WWI", "A British colonial cover-up", "A French revolutionary trial"]),
    ("Who wrote 'J'Accuse' during the Dreyfus Affair?", "Émile Zola", ["Victor Hugo", "Alexandre Dumas", "Charles Péguy"]),
    ("What was Pan-Africanism?", "A movement promoting solidarity and political unity among African and diaspora peoples", ["A movement to unite all African nations under one government", "A 19th-century European colonial ideology", "A movement to repatriate all Africans to Africa"]),
    ("Who was Marcus Garvey?", "A Jamaican political activist who promoted Black pride and the Back-to-Africa movement", ["The founder of the NAACP", "An African-American civil rights leader in the 1960s", "A Jamaican independence leader"]),
    ("What was the Zimmermann Telegram?", "A 1917 German proposal for Mexico to attack the USA in exchange for territory", ["A secret British peace offer to Germany", "A French request for US troops", "A Russian call for a separate peace"]),
    ("What was the Fourteen Points?", "Woodrow Wilson's 1918 plan for post-WWI peace based on self-determination and a League of Nations", ["A German peace proposal", "A British war aims document", "A peace plan rejected by all parties"]),
    ("What was the Washington Naval Treaty (1922)?", "An agreement limiting the naval power of major powers after WWI", ["A treaty ending the Pacific War", "A US-Japan trade agreement", "A naval alliance against Germany"]),
    ("What was the Dawes Plan?", "A 1924 arrangement restructuring German war reparations with US loans", ["A British plan to rebuild Germany after WWII", "A US plan for European economic recovery", "A German plan to avoid WWI reparations"]),
    ("What was the Holocaust's systematic killing centre known as?", "Extermination camp (vernichtungslager)", ["Concentration camp only", "Forced labour camp only", "Internment camp"]),
    ("What was the Wannsee Conference?", "A 1942 Nazi meeting coordinating the Final Solution — the genocide of Jews", ["A meeting planning the invasion of the USSR", "A Nazi-Soviet diplomatic summit", "A German war crimes tribunal"]),
    ("What was the Atlantic Charter?", "A 1941 joint declaration by Roosevelt and Churchill outlining post-war goals", ["A secret US-UK military alliance", "A naval treaty controlling Atlantic shipping", "The founding document of NATO"]),
    ("What was the Bretton Woods Agreement?", "A 1944 system establishing the US dollar as global reserve currency and creating the IMF and World Bank", ["A post-war European currency union", "A trade deal replacing the gold standard", "A peace treaty ending WWII economically"]),
    ("What was Decolonization?", "The post-WWII process of former European colonies gaining independence", ["The removal of colonial goods from European markets", "Europeans returning home from colonies", "A UN program to pay reparations to former colonies"]),
    ("What was the Non-Aligned Movement?", "Nations that chose not to align with either the US or Soviet blocs during the Cold War", ["A military alliance between African nations", "A trade bloc opposing the West", "A movement of nations allied with China"]),
    ("Who was Patrice Lumumba?", "The first Prime Minister of the Democratic Republic of Congo, assassinated in 1961", ["A Kenyan independence leader", "A South African anti-apartheid figure", "A Ghanaian president"]),
    ("What was the Space Race?", "A Cold War competition between the USA and USSR to achieve spaceflight milestones", ["A race to develop intercontinental missiles", "A commercial competition for satellite technology", "A scientific cooperation program"]),
    ("What was Sputnik?", "The first artificial Earth satellite, launched by the USSR in 1957", ["The first US space shuttle", "The first satellite to orbit the Moon", "A Soviet spy satellite over the USA"]),
    ("Who was the first woman in space?", "Valentina Tereshkova", ["Svetlana Savitskaya", "Sally Ride", "Christa McAuliffe"]),
    ("What was the My Lai Massacre?", "A 1968 mass killing of Vietnamese civilians by US soldiers", ["A North Vietnamese attack on US troops", "A South Vietnamese government atrocity", "A battle in the Tet Offensive"]),
    ("What was the Tet Offensive?", "A 1968 coordinated North Vietnamese attack that shifted US public opinion against the war", ["The final North Vietnamese victory ending the war", "A US surprise attack on Hanoi", "The first major US victory in Vietnam"]),
    ("What was détente?", "A relaxation of Cold War tensions in the 1970s, especially between the US and USSR/China", ["A French policy of neutrality", "A complete end to the Cold War", "A Soviet strategy to expand influence"]),
    ("What was the Helsinki Accords (1975)?", "An agreement recognizing European borders and including human rights provisions during the Cold War", ["A nuclear arms reduction treaty", "A peace treaty ending the Korean War", "A trade agreement between East and West"]),
    ("What was the Iran Hostage Crisis?", "The 1979-1981 captivity of 52 US diplomatic staff by Iranian revolutionaries", ["An Iranian attack on a US naval vessel", "A US bombing of Tehran", "A failed US invasion of Iran"]),
    ("What caused the fall of the Romanov dynasty?", "WWI military failures, economic hardship, and political unrest leading to the 1917 revolution", ["A palace coup by Lenin's Bolsheviks", "A German-sponsored revolution", "A military mutiny over food shortages"]),
    ("What was the Gulag?", "The Soviet system of forced labour camps where millions were imprisoned", ["A Soviet secret police force", "A Soviet nuclear weapons programme", "Soviet internal exile to Siberia"]),
    ("What was the Treaty of Brest-Litovsk?", "A 1918 separate peace between Bolshevik Russia and the Central Powers, removing Russia from WWI", ["A 1919 peace treaty redrawn after WWI", "A 1917 armistice between Germany and France", "A 1918 agreement creating the League of Nations"]),
    ("What was the Molotov-Ribbentrop Pact?", "A 1939 non-aggression pact between Nazi Germany and the USSR with secret protocols dividing Eastern Europe", ["A 1939 full military alliance between Germany and Japan", "A 1938 agreement letting Germany annex Czechoslovakia", "A Soviet-Finnish ceasefire"]),
    ("What was the Anschluss?", "The 1938 annexation of Austria into Nazi Germany, welcomed by many Austrians", ["Germany's occupation of the Rhineland in 1936", "Germany's annexation of the Sudetenland", "Germany's capture of Danzig in 1939"]),
    ("What was the Munich Agreement (1938)?", "A pact allowing Hitler to annex the Sudetenland; Chamberlain called it 'peace for our time'", ["A 1938 agreement to create a European federation", "A 1919 treaty governing Central European borders", "A secret protocol between Britain and Germany about Poland"]),
    ("What was the Phoney War?", "The period of inactivity on the Western Front from late 1939 to early 1940, after Poland's fall", ["German deception operations before the invasion of France", "A British propaganda campaign calling WWI a 'phoney war'", "The false armistice reports in November 1918"]),
    ("What was the Maginot Line?", "A line of French fortifications along the Franco-German border, bypassed when Germany invaded through Belgium in 1940", ["A German defensive wall facing France", "A Belgian fortified line along its eastern border", "A British anti-tank barrier in North Africa"]),
    ("What was the Miracle of Dunkirk?", "The 1940 emergency evacuation of over 330,000 Allied troops from the beaches of Dunkirk, France", ["A British counter-offensive that stopped the German advance", "The successful RAF defence of the English Channel", "A French commando operation behind German lines"]),
    ("What was the Winter War?", "The 1939-1940 Soviet invasion of Finland, which Finland resisted far longer than expected with massive Soviet losses", ["Germany's invasion of Norway and Denmark", "The Soviet invasion of Poland in September 1939", "A Scandinavian civil conflict in 1939"]),
    ("What was the 'Final Solution' (Endlösung)?", "The Nazi programme for the systematic genocide of European Jews during WWII", ["A plan to deport Jews only from Germany", "A post-war proposal for German territorial reorganisation", "A Nazi propaganda label for forced emigration"]),
    ("What was the Appeasement policy?", "Britain and France's strategy in the 1930s of conceding to Hitler's demands to avoid war", ["Germany's strategy to avoid fighting on two fronts", "The League of Nations' principle of non-intervention", "A French policy of fortification over confrontation"]),
    ("What does Kristallnacht literally mean?", "Night of Broken Glass — named for the shattered windows of Jewish businesses attacked by Nazis", ["Night of the Long Knives", "Night of Fire, referring to burning synagogues", "Night of Screams, referring to people dragged from homes"]),
    ("What was the Second Front demanded by Stalin in WWII?", "An Allied invasion of Western Europe (realised as D-Day in 1944) to relieve pressure on the Soviet Union", ["A US campaign to invade Japan before the Pacific was won", "The Pacific Theatre of the war against Japan", "A British campaign in North Africa against Rommel"]),
    ("What were the Nuremberg Laws (1935)?", "Nazi laws stripping Jews of German citizenship and banning marriages between Jews and non-Jews", ["Laws governing war crimes tribunals after WWII", "Laws banning Jews from public office in 1933", "Laws authorising Jewish emigration from Germany"]),
    ("Who was Reinhard Heydrich?", "A chief architect of the Holocaust, head of the Reich Security Main Office, assassinated by Czech partisans in 1942", ["The commandant of Auschwitz concentration camp", "The founder of the SS", "Himmler's predecessor as head of the Gestapo"]),
    ("What was the Battle of Britain?", "The 1940 air campaign where the RAF successfully defended Britain against the Luftwaffe, preventing a German invasion", ["A 1940 naval battle in the North Sea", "The German bombing campaign against London in 1944", "The Allied strategic air campaign over Germany in 1943"]),
    ("What was the Second Sino-Japanese War?", "Japan's invasion and occupation of large parts of China from 1937 to 1945", ["A civil war inside China fought simultaneously with WWII", "A war between China and Japan after 1945", "Japan's colonization of Manchuria beginning in 1931"]),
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
