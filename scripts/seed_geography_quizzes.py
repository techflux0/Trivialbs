#!/usr/bin/env python3
"""Seed 300 GEOGRAPHY trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/geography/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_geography_quizzes.py --service service.json --dry-run
    python scripts/seed_geography_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "geography"
CATEGORY_NAME = "Geography"
SHUFFLE_SEED = 20240901

EASY: List[Tuple[str, str, List[str]]] = [
    ("What is the largest ocean on Earth?", "Pacific Ocean", ["Atlantic Ocean", "Indian Ocean", "Arctic Ocean"]),
    ("What is the longest river in the world?", "Nile", ["Amazon", "Mississippi", "Yangtze"]),
    ("What is the largest continent?", "Asia", ["Africa", "Europe", "North America"]),
    ("What is the smallest continent?", "Australia", ["Europe", "Antarctica", "South America"]),
    ("What is the highest mountain in the world?", "Mount Everest", ["K2", "Mount Kilimanjaro", "Mont Blanc"]),
    ("What is the capital of France?", "Paris", ["Lyon", "Marseille", "Nice"]),
    ("What is the capital of the United Kingdom?", "London", ["Edinburgh", "Manchester", "Birmingham"]),
    ("What is the capital of the United States?", "Washington D.C.", ["New York", "Los Angeles", "Chicago"]),
    ("What is the capital of Japan?", "Tokyo", ["Kyoto", "Osaka", "Hiroshima"]),
    ("What is the capital of Australia?", "Canberra", ["Sydney", "Melbourne", "Brisbane"]),
    ("What is the capital of Canada?", "Ottawa", ["Toronto", "Vancouver", "Montreal"]),
    ("What is the capital of Germany?", "Berlin", ["Munich", "Hamburg", "Frankfurt"]),
    ("What is the capital of Italy?", "Rome", ["Milan", "Venice", "Naples"]),
    ("What is the capital of Spain?", "Madrid", ["Barcelona", "Seville", "Valencia"]),
    ("What is the capital of Brazil?", "Brasilia", ["Rio de Janeiro", "São Paulo", "Salvador"]),
    ("What is the capital of China?", "Beijing", ["Shanghai", "Hong Kong", "Guangzhou"]),
    ("What is the capital of Russia?", "Moscow", ["Saint Petersburg", "Kiev", "Novosibirsk"]),
    ("What is the capital of India?", "New Delhi", ["Mumbai", "Kolkata", "Chennai"]),
    ("What continent is Egypt in?", "Africa", ["Asia", "Europe", "South America"]),
    ("What continent is Brazil in?", "South America", ["Africa", "Europe", "Asia"]),
    ("What continent is Mexico in?", "North America", ["South America", "Europe", "Asia"]),
    ("What is the largest desert in the world?", "Sahara", ["Gobi", "Kalahari", "Atacama"]),
    ("Which country is shaped like a boot?", "Italy", ["Spain", "Greece", "Portugal"]),
    ("What is the largest country in the world by area?", "Russia", ["Canada", "China", "USA"]),
    ("What is the smallest country in the world?", "Vatican City", ["Monaco", "San Marino", "Liechtenstein"]),
    ("What line divides Earth into northern and southern hemispheres?", "Equator", ["Prime Meridian", "Tropic of Cancer", "Arctic Circle"]),
    ("What line runs through Greenwich, England, at 0 degrees longitude?", "Prime Meridian", ["Equator", "International Date Line", "Tropic of Capricorn"]),
    ("What ocean lies between the Americas and Europe/Africa?", "Atlantic Ocean", ["Pacific Ocean", "Indian Ocean", "Arctic Ocean"]),
    ("What sea lies between Europe and Africa?", "Mediterranean Sea", ["Red Sea", "Black Sea", "Caspian Sea"]),
    ("What mountain range separates Europe from Asia in Russia?", "Ural Mountains", ["Alps", "Caucasus", "Himalayas"]),
    ("What mountain range contains Mount Everest?", "Himalayas", ["Andes", "Alps", "Rockies"]),
    ("What is the largest lake in the world by area?", "Caspian Sea", ["Lake Superior", "Lake Victoria", "Lake Baikal"]),
    ("What is the deepest lake in the world?", "Lake Baikal", ["Lake Tanganyika", "Caspian Sea", "Lake Superior"]),
    ("What river runs through Egypt?", "Nile", ["Congo", "Niger", "Zambezi"]),
    ("What river runs through London?", "Thames", ["Seine", "Rhine", "Danube"]),
    ("What river runs through Paris?", "Seine", ["Rhine", "Loire", "Rhône"]),
    ("What river runs through Egypt and is the longest in Africa?", "Nile", ["Congo", "Zambezi", "Niger"]),
    ("What is the capital of South Africa (administrative)?", "Pretoria", ["Cape Town", "Johannesburg", "Durban"]),
    ("What is the capital of Kenya?", "Nairobi", ["Mombasa", "Kampala", "Dar es Salaam"]),
    ("What is the capital of Argentina?", "Buenos Aires", ["Montevideo", "Santiago", "Lima"]),
    ("What country contains the Amazon rainforest?", "Brazil", ["Peru", "Colombia", "Venezuela"]),
    ("What is the capital of Greece?", "Athens", ["Thessaloniki", "Sparta", "Corinth"]),
    ("What is the capital of Egypt?", "Cairo", ["Alexandria", "Luxor", "Giza"]),
    ("What is the capital of Mexico?", "Mexico City", ["Guadalajara", "Monterrey", "Cancún"]),
    ("What is the capital of Turkey?", "Ankara", ["Istanbul", "Izmir", "Bursa"]),
    ("What is the capital of Saudi Arabia?", "Riyadh", ["Jeddah", "Mecca", "Medina"]),
    ("What is the capital of Nigeria?", "Abuja", ["Lagos", "Kano", "Port Harcourt"]),
    ("Which country has the most people in the world?", "India", ["China", "USA", "Indonesia"]),
    ("What is the capital of South Korea?", "Seoul", ["Busan", "Incheon", "Daegu"]),
    ("What is the capital of Portugal?", "Lisbon", ["Porto", "Braga", "Coimbra"]),
    ("What is the tallest mountain in Africa?", "Mount Kilimanjaro", ["Mount Kenya", "Ras Dashen", "Mount Elgon"]),
    ("What is the tallest mountain in North America?", "Denali", ["Mount Logan", "Mount Whitney", "Pikes Peak"]),
    ("What continent is Antarctica?", "A continent", ["An island", "A country", "An ice shelf"]),
    ("What is the capital of the Netherlands?", "Amsterdam", ["Rotterdam", "The Hague", "Utrecht"]),
    ("What is the capital of Sweden?", "Stockholm", ["Gothenburg", "Malmö", "Uppsala"]),
    ("What is the capital of Norway?", "Oslo", ["Bergen", "Trondheim", "Stavanger"]),
    ("What is the capital of Denmark?", "Copenhagen", ["Aarhus", "Odense", "Aalborg"]),
    ("What is the capital of Poland?", "Warsaw", ["Kraków", "Gdańsk", "Wrocław"]),
    ("What is the capital of Switzerland?", "Bern", ["Zurich", "Geneva", "Basel"]),
    ("What is the capital of Austria?", "Vienna", ["Salzburg", "Innsbruck", "Graz"]),
    ("What is the capital of Belgium?", "Brussels", ["Antwerp", "Ghent", "Bruges"]),
    ("What is the capital of the Czech Republic?", "Prague", ["Brno", "Ostrava", "Plzeň"]),
    ("What is the capital of Hungary?", "Budapest", ["Debrecen", "Pécs", "Győr"]),
    ("What is the capital of Romania?", "Bucharest", ["Cluj-Napoca", "Timișoara", "Iași"]),
    ("What is the capital of Ukraine?", "Kyiv", ["Kharkiv", "Odessa", "Lviv"]),
    ("What is the capital of Pakistan?", "Islamabad", ["Karachi", "Lahore", "Peshawar"]),
    ("What is the capital of Indonesia?", "Jakarta", ["Surabaya", "Bandung", "Medan"]),
    ("What is the capital of Thailand?", "Bangkok", ["Chiang Mai", "Phuket", "Pattaya"]),
    ("What is the capital of Malaysia?", "Kuala Lumpur", ["George Town", "Johor Bahru", "Ipoh"]),
    ("What is the capital of the Philippines?", "Manila", ["Cebu", "Davao", "Quezon City"]),
    ("What island country lies south of India?", "Sri Lanka", ["Maldives", "Seychelles", "Madagascar"]),
    ("What island is the world's largest?", "Greenland", ["New Guinea", "Borneo", "Madagascar"]),
    ("What country has the longest coastline in the world?", "Canada", ["Russia", "Australia", "Norway"]),
    ("What is the capital of New Zealand?", "Wellington", ["Auckland", "Christchurch", "Hamilton"]),
    ("What country does the Eiffel Tower belong to?", "France", ["Belgium", "Switzerland", "Luxembourg"]),
    ("In which country would you find the Great Wall?", "China", ["Japan", "South Korea", "Mongolia"]),
    ("What is the capital of Morocco?", "Rabat", ["Casablanca", "Marrakech", "Fez"]),
    ("What is the capital of Ethiopia?", "Addis Ababa", ["Asmara", "Djibouti City", "Kampala"]),
    ("What is the famous river in South America that flows through the Amazon rainforest?", "Amazon", ["Orinoco", "Paraná", "Río de la Plata"]),
    ("What is the name of the sea between Saudi Arabia and Africa?", "Red Sea", ["Arabian Sea", "Persian Gulf", "Mediterranean Sea"]),
    ("What is the capital of Israel?", "Jerusalem", ["Tel Aviv", "Haifa", "Beer Sheba"]),
    ("What country has the most natural lakes in the world?", "Canada", ["Russia", "USA", "Finland"]),
    ("What U.S. state is the largest by area?", "Alaska", ["Texas", "California", "Montana"]),
    ("What U.S. state is known as the Sunshine State?", "Florida", ["California", "Hawaii", "Arizona"]),
    ("What U.S. state is known as the Lone Star State?", "Texas", ["California", "Nevada", "Arizona"]),
    ("What European country is divided by the Rhine and Danube rivers?", "Germany", ["France", "Switzerland", "Austria"]),
    ("What strait separates Europe from Africa at Gibraltar?", "Strait of Gibraltar", ["Bosporus", "Strait of Hormuz", "Strait of Malacca"]),
    ("What channel separates England from France?", "English Channel", ["North Sea", "Irish Sea", "Strait of Dover"]),
    ("What is the capital of Vietnam?", "Hanoi", ["Ho Chi Minh City", "Da Nang", "Hue"]),
    ("What is the capital of Iran?", "Tehran", ["Isfahan", "Shiraz", "Mashhad"]),
    ("What is the capital of Iraq?", "Baghdad", ["Basra", "Mosul", "Erbil"]),
    ("What is the capital of Colombia?", "Bogotá", ["Medellín", "Cali", "Cartagena"]),
    ("What is the capital of Peru?", "Lima", ["Cusco", "Arequipa", "Trujillo"]),
    ("What is the capital of Chile?", "Santiago", ["Valparaíso", "Concepción", "Antofagasta"]),
    ("What peninsula do Spain and Portugal share?", "Iberian Peninsula", ["Balkan Peninsula", "Scandinavian Peninsula", "Italian Peninsula"]),
    ("What is the capital of Finland?", "Helsinki", ["Tampere", "Turku", "Espoo"]),
    ("What volcano famously destroyed Pompeii?", "Mount Vesuvius", ["Mount Etna", "Stromboli", "Santorini"]),
    ("What is the name of the narrow strip of land connecting North and South America?", "Isthmus of Panama", ["Strait of Magellan", "Darien Gap", "Gulf of Mexico"]),
    ("What is the largest country in South America?", "Brazil", ["Argentina", "Peru", "Colombia"]),
    ("What ocean lies to the east of Africa?", "Indian Ocean", ["Atlantic Ocean", "Pacific Ocean", "Arctic Ocean"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What is the capital of Kazakhstan?", "Astana", ["Almaty", "Shymkent", "Karaganda"]),
    ("What is the capital of Myanmar?", "Naypyidaw", ["Yangon", "Mandalay", "Bago"]),
    ("What is the capital of Sri Lanka (executive)?", "Sri Jayawardenepura Kotte", ["Colombo", "Kandy", "Galle"]),
    ("What African country has the largest population?", "Nigeria", ["Ethiopia", "Egypt", "DR Congo"]),
    ("What is the longest river in South America?", "Amazon", ["Paraná", "Orinoco", "São Francisco"]),
    ("What is the tallest mountain in South America?", "Aconcagua", ["Ojos del Salado", "Huascarán", "Monte Pissis"]),
    ("What is the tallest mountain in Europe?", "Mont Blanc", ["Matterhorn", "Eiger", "Mount Elbrus"]),
    ("What is the driest non-polar desert on Earth?", "Atacama", ["Sahara", "Gobi", "Arabian"]),
    ("What is the largest country in Africa by area?", "Algeria", ["DR Congo", "Sudan", "Libya"]),
    ("What is the most populous country in Africa?", "Nigeria", ["Ethiopia", "Egypt", "Tanzania"]),
    ("What body of water does the Panama Canal connect?", "Pacific and Atlantic oceans", ["Pacific and Indian oceans", "Caribbean and Mediterranean", "Atlantic and Arctic oceans"]),
    ("What is the smallest country in South America?", "Suriname", ["Uruguay", "Guyana", "Ecuador"]),
    ("What is the capital of Bangladesh?", "Dhaka", ["Chittagong", "Khulna", "Rajshahi"]),
    ("What is the capital of Nepal?", "Kathmandu", ["Pokhara", "Bhaktapur", "Lalitpur"]),
    ("What is the capital of Afghanistan?", "Kabul", ["Kandahar", "Herat", "Mazar-i-Sharif"]),
    ("What is the most populous city in the world?", "Tokyo", ["Delhi", "Shanghai", "São Paulo"]),
    ("What is the highest navigable lake in the world?", "Lake Titicaca", ["Lake Baikal", "Lake Tanganyika", "Qinghai Lake"]),
    ("What is the capital of Bolivia (seat of government)?", "La Paz", ["Sucre", "Cochabamba", "Santa Cruz"]),
    ("What is the capital of Paraguay?", "Asunción", ["Ciudad del Este", "Encarnación", "Concepción"]),
    ("What is the capital of Uruguay?", "Montevideo", ["Salto", "Paysandú", "Colonia"]),
    ("What is the capital of Ecuador?", "Quito", ["Guayaquil", "Cuenca", "Ambato"]),
    ("What is the capital of Venezuela?", "Caracas", ["Maracaibo", "Valencia", "Barquisimeto"]),
    ("What country has the most volcanoes?", "Indonesia", ["Japan", "USA", "Russia"]),
    ("What is the largest river in Europe by discharge?", "Volga", ["Rhine", "Danube", "Dnieper"]),
    ("What is the longest river in Europe?", "Volga", ["Rhine", "Danube", "Don"]),
    ("What is the smallest country in Africa?", "Seychelles", ["Comoros", "Djibouti", "São Tomé"]),
    ("What is the capital of Tanzania?", "Dodoma", ["Dar es Salaam", "Zanzibar", "Arusha"]),
    ("What is the capital of Ghana?", "Accra", ["Kumasi", "Tamale", "Cape Coast"]),
    ("What is the capital of Senegal?", "Dakar", ["Thiès", "Saint-Louis", "Ziguinchor"]),
    ("What is the capital of Ivory Coast (official)?", "Yamoussoukro", ["Abidjan", "Bouaké", "Daloa"]),
    ("What is the name of the large island off the southeast coast of Africa?", "Madagascar", ["Réunion", "Mauritius", "Seychelles"]),
    ("What is the capital of Madagascar?", "Antananarivo", ["Toamasina", "Mahajanga", "Toliara"]),
    ("What is the capital of Mozambique?", "Maputo", ["Beira", "Nampula", "Quelimane"]),
    ("What is the capital of Zimbabwe?", "Harare", ["Bulawayo", "Mutare", "Gweru"]),
    ("What is the capital of Zambia?", "Lusaka", ["Livingstone", "Ndola", "Kitwe"]),
    ("What is the capital of Angola?", "Luanda", ["Huambo", "Lobito", "Benguela"]),
    ("What is the capital of the Democratic Republic of Congo?", "Kinshasa", ["Lubumbashi", "Mbuji-Mayi", "Kisangani"]),
    ("What is the capital of Cameroon?", "Yaoundé", ["Douala", "Garoua", "Bamenda"]),
    ("What is the capital of Sudan?", "Khartoum", ["Omdurman", "Port Sudan", "Kassala"]),
    ("What is the capital of Libya?", "Tripoli", ["Benghazi", "Misrata", "Sabha"]),
    ("What is the capital of Tunisia?", "Tunis", ["Sfax", "Sousse", "Bizerte"]),
    ("What is the capital of Algeria?", "Algiers", ["Oran", "Constantine", "Annaba"]),
    ("What is the capital of Jordan?", "Amman", ["Zarqa", "Irbid", "Aqaba"]),
    ("What is the capital of Lebanon?", "Beirut", ["Tripoli", "Sidon", "Tyre"]),
    ("What is the capital of Syria?", "Damascus", ["Aleppo", "Homs", "Hama"]),
    ("What is the capital of Oman?", "Muscat", ["Salalah", "Sohar", "Nizwa"]),
    ("What is the capital of the UAE?", "Abu Dhabi", ["Dubai", "Sharjah", "Ajman"]),
    ("What is the capital of Kuwait?", "Kuwait City", ["Ahmadi", "Hawally", "Salmiya"]),
    ("What is the capital of Qatar?", "Doha", ["Al Wakrah", "Al Rayyan", "Umm Salal"]),
    ("What is the capital of Bahrain?", "Manama", ["Muharraq", "Riffa", "Hamad Town"]),
    ("What is the capital of Georgia (country)?", "Tbilisi", ["Kutaisi", "Batumi", "Rustavi"]),
    ("What is the capital of Armenia?", "Yerevan", ["Gyumri", "Vanadzor", "Vagharshapat"]),
    ("What is the capital of Azerbaijan?", "Baku", ["Ganja", "Sumqayit", "Lankaran"]),
    ("What is the capital of Uzbekistan?", "Tashkent", ["Samarkand", "Namangan", "Andijan"]),
    ("What is the capital of Mongolia?", "Ulaanbaatar", ["Erdenet", "Darkhan", "Choibalsan"]),
    ("What is the capital of North Korea?", "Pyongyang", ["Hamhung", "Chongjin", "Wonsan"]),
    ("What is the capital of Cambodia?", "Phnom Penh", ["Siem Reap", "Battambang", "Sihanoukville"]),
    ("What is the capital of Laos?", "Vientiane", ["Luang Prabang", "Savannakhet", "Pakse"]),
    ("What is the largest city in Southeast Asia?", "Jakarta", ["Bangkok", "Manila", "Ho Chi Minh City"]),
    ("What is the largest city in Australia?", "Sydney", ["Melbourne", "Brisbane", "Perth"]),
    ("What is the capital of Papua New Guinea?", "Port Moresby", ["Lae", "Madang", "Wewak"]),
    ("What ocean is between Africa and Australia?", "Indian Ocean", ["Pacific Ocean", "Atlantic Ocean", "Southern Ocean"]),
    ("What are the five Nordic countries?", "Denmark, Finland, Iceland, Norway, Sweden", ["Denmark, Estonia, Finland, Norway, Latvia", "Denmark, Finland, Germany, Norway, Sweden", "Finland, Iceland, Latvia, Norway, Sweden"]),
    ("What is the capital of Iceland?", "Reykjavik", ["Akureyri", "Keflavik", "Selfoss"]),
    ("What is the capital of Ireland?", "Dublin", ["Cork", "Galway", "Limerick"]),
    ("What is the capital of Croatia?", "Zagreb", ["Split", "Dubrovnik", "Rijeka"]),
    ("What is the capital of Serbia?", "Belgrade", ["Novi Sad", "Niš", "Kragujevac"]),
    ("What is the capital of Slovakia?", "Bratislava", ["Košice", "Prešov", "Žilina"]),
    ("What is the capital of Slovenia?", "Ljubljana", ["Maribor", "Celje", "Kranj"]),
    ("What is the capital of Bosnia and Herzegovina?", "Sarajevo", ["Banja Luka", "Mostar", "Tuzla"]),
    ("What is the capital of Albania?", "Tirana", ["Durrës", "Vlorë", "Shkodër"]),
    ("What is the capital of North Macedonia?", "Skopje", ["Bitola", "Ohrid", "Kumanovo"]),
    ("What is the capital of Montenegro?", "Podgorica", ["Nikšić", "Herceg Novi", "Kotor"]),
    ("What is the capital of Kosovo?", "Pristina", ["Prizren", "Peja", "Gjakova"]),
    ("What is the capital of Moldova?", "Chișinău", ["Tiraspol", "Bălți", "Bender"]),
    ("What is the capital of Belarus?", "Minsk", ["Homel", "Brest", "Hrodna"]),
    ("What is the capital of Latvia?", "Riga", ["Daugavpils", "Jelgava", "Jūrmala"]),
    ("What is the capital of Lithuania?", "Vilnius", ["Kaunas", "Klaipėda", "Šiauliai"]),
    ("What is the capital of Estonia?", "Tallinn", ["Tartu", "Narva", "Pärnu"]),
    ("What is the capital of Luxembourg?", "Luxembourg City", ["Esch-sur-Alzette", "Differdange", "Dudelange"]),
    ("What is the capital of Malta?", "Valletta", ["Birkirkara", "Mosta", "Qormi"]),
    ("What is the capital of Cyprus?", "Nicosia", ["Limassol", "Larnaca", "Paphos"]),
    ("What is the Tropic of Capricorn?", "Latitude of about 23.5 degrees south", ["Longitude of 0 degrees", "Latitude of 23.5 degrees north", "The South Pole"]),
    ("What is the Arctic Circle?", "Latitude of about 66.5 degrees north", ["Longitude of 180 degrees", "Latitude of 90 degrees north", "The boundary of Antarctica"]),
    ("What is the International Date Line?", "180 degrees longitude where the date changes", ["0 degrees longitude", "The Equator", "The Arctic Circle"]),
    ("What straits connect the Black Sea to the Sea of Marmara?", "Bosphorus", ["Dardanelles", "Strait of Gibraltar", "Strait of Messina"]),
    ("What is the capital of Cuba?", "Havana", ["Santiago de Cuba", "Camagüey", "Holguín"]),
    ("What is the capital of Jamaica?", "Kingston", ["Montego Bay", "Mandeville", "Spanish Town"]),
    ("What is the capital of Haiti?", "Port-au-Prince", ["Cap-Haïtien", "Gonaïves", "Delmas"]),
    ("What is the capital of the Dominican Republic?", "Santo Domingo", ["Santiago", "La Romana", "San Pedro de Macorís"]),
    ("What is the capital of Guatemala?", "Guatemala City", ["Quetzaltenango", "Antigua", "Escuintla"]),
    ("What is the capital of Honduras?", "Tegucigalpa", ["San Pedro Sula", "La Ceiba", "Choloma"]),
    ("What is the capital of El Salvador?", "San Salvador", ["Santa Ana", "Soyapango", "San Miguel"]),
    ("What is the capital of Nicaragua?", "Managua", ["León", "Granada", "Masaya"]),
    ("What is the capital of Costa Rica?", "San José", ["Liberia", "Alajuela", "Cartago"]),
    ("What is the capital of Panama?", "Panama City", ["Colón", "David", "Chitré"]),
    ("What famous canal connects the Atlantic and Pacific in Central America?", "Panama Canal", ["Suez Canal", "Kiel Canal", "Erie Canal"]),
    ("What famous canal connects the Mediterranean and Red seas?", "Suez Canal", ["Panama Canal", "Kiel Canal", "Corinth Canal"]),
    ("What is the capital of Singapore?", "Singapore City", ["Jurong", "Tampines", "Ang Mo Kio"]),
    ("What is the capital of Brunei Darussalam?", "Bandar Seri Begawan", ["Kuala Belait", "Seria", "Tutong"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is the capital of Timor-Leste (East Timor)?", "Dili", ["Baucau", "Maliana", "Suai"]),
    ("What is the capital of Brunei?", "Bandar Seri Begawan", ["Kuala Belait", "Seria", "Tutong"]),
    ("What is the capital of Bhutan?", "Thimphu", ["Paro", "Punakha", "Phuentsholing"]),
    ("What is the capital of Maldives?", "Malé", ["Addu City", "Kulhudhuffushi", "Fuvahmulah"]),
    ("What is the capital of Turkmenistan?", "Ashgabat", ["Türkmenabat", "Mary", "Balkanabat"]),
    ("What is the capital of Tajikistan?", "Dushanbe", ["Khujand", "Kulob", "Qurghonteppa"]),
    ("What is the capital of Kyrgyzstan?", "Bishkek", ["Osh", "Jalal-Abad", "Karakol"]),
    ("What is the capital of Uzbekistan's second largest city?", "Samarkand", ["Namangan", "Andijan", "Nukus"]),
    ("What is the exclave of Azerbaijan, geographically separated from the main territory?", "Nakhchivan", ["Nagorno-Karabakh", "Absheron", "Shirvan"]),
    ("What country completely surrounds Lesotho?", "South Africa", ["Mozambique", "Zimbabwe", ["Botswana"][0]]),
    ("What country completely surrounds San Marino?", "Italy", ["France", "Switzerland", "Austria"]),
    ("What country completely surrounds Vatican City?", "Italy", ["France", "Switzerland", "Austria"]),
    ("What is the Malay Archipelago's largest island?", "Borneo", ["Sumatra", "Java", "Sulawesi"]),
    ("What is the southernmost capital city in the world?", "Wellington", ["Buenos Aires", "Canberra", "Cape Town"]),
    ("What is the northernmost capital city in the world?", "Reykjavik", ["Oslo", "Helsinki", "Nuuk"]),
    ("What is the highest capital city in the world?", "La Paz", ["Quito", "Bogotá", "Addis Ababa"]),
    ("What is the most densely populated country in the world?", "Monaco", ["Singapore", "Bahrain", "Vatican City"]),
    ("What is the least densely populated country in the world?", "Mongolia", ["Namibia", "Australia", "Iceland"]),
    ("What is the longest mountain range in the world?", "Andes", ["Himalayas", "Rocky Mountains", "Mid-Ocean Ridge"]),
    ("What is the world's longest mountain range including underwater ranges?", "Mid-Ocean Ridge", ["Andes", "Himalayas", "Rocky Mountains"]),
    ("What is the deepest point in the ocean?", "Mariana Trench", ["Puerto Rico Trench", "Java Trench", "Tonga Trench"]),
    ("In which ocean is the Mariana Trench located?", "Pacific Ocean", ["Atlantic Ocean", "Indian Ocean", "Arctic Ocean"]),
    ("What is the name of the supercontinent that existed 300 million years ago?", "Pangaea", ["Gondwana", "Laurasia", "Rodinia"]),
    ("What two continents did Pangaea split into first?", "Laurasia and Gondwana", ["North America and Africa", "Eurasia and South America", "Europe and Australia"]),
    ("What is the largest active volcano in the world?", "Mauna Loa", ["Etna", "Kilimanjaro", "Vesuvius"]),
    ("What is the 'Ring of Fire'?", "A belt of volcanoes and earthquakes around the Pacific", ["A chain of deserts in Africa", "A system of ridges in the Atlantic", "A polar ice ring"]),
    ("What is the Sahel?", "Semi-arid zone south of the Sahara", ["A river in West Africa", "A mountain range in North Africa", "A coastal strip of Tunisia"]),
    ("What is the world's largest swamp?", "Pantanal", ["Sundarbans", "Okavango Delta", "Everglades"]),
    ("What is the world's largest wetland?", "Pantanal", ["Sundarbans", "Amazon floodplain", "Niger Delta"]),
    ("What is the largest bay in the world by area?", "Hudson Bay", ["Bay of Bengal", "Gulf of Mexico", "Baffin Bay"]),
    ("What is the largest gulf in the world?", "Gulf of Mexico", ["Persian Gulf", "Bay of Bengal", "Gulf of Guinea"]),
    ("What is the second largest ocean?", "Atlantic Ocean", ["Indian Ocean", "Arctic Ocean", "Southern Ocean"]),
    ("What is the Fertile Crescent?", "A historic region in the Middle East with early agriculture", ["A coastal area of West Africa", "An island chain in the Pacific", "A mountain zone in Central Asia"]),
    ("What tectonic event causes the Himalayan mountains to keep growing?", "Indian Plate colliding with the Eurasian Plate", ["African Plate pulling away from Eurasia", "Pacific Plate subducting under Asia", "Arabian Plate rotating"]),
    ("What is the name of the process where tectonic plates move apart?", "Divergence", ["Convergence", "Subduction", "Transform"]),
    ("What is the process where one tectonic plate moves under another?", "Subduction", ["Divergence", "Obduction", "Accretion"]),
    ("What is a fjord?", "A narrow sea inlet carved by a glacier", ["A flat grassy plain", "A deep underground river", "A volcanic crater lake"]),
    ("What country has the most fjords?", "Norway", ["New Zealand", "Canada", "Iceland"]),
    ("What is the name of the oceanic current that warms Western Europe?", "Gulf Stream", ["Humboldt Current", "Benguela Current", "Labrador Current"]),
    ("What current off Peru's coast is associated with El Niño?", "Humboldt Current", ["Gulf Stream", "North Atlantic Drift", "Kuroshio Current"]),
    ("El Niño is characterised by what change in the Pacific Ocean?", "Warming of central and eastern Pacific", ["Cooling of central Pacific", "Drying of Indian Ocean", "Freezing of Arctic waters"]),
    ("What is the name of the cold desert occupying much of southern Argentina and Chile?", "Patagonian Desert", ["Atacama", "Valdes", "Fuegian"]),
    ("What is the Deccan Plateau?", "A large elevated plain in central and southern India", ["A highland in southern China", "A desert plateau in Pakistan", "A volcanic island chain in Indonesia"]),
    ("What is the Tibetan Plateau often called?", "The Roof of the World", ["The Spine of Asia", "The High Steppe", "The Frozen Plain"]),
    ("What is the average elevation of the Tibetan Plateau?", "About 4,500 metres above sea level", ["About 1,000 metres", "About 8,000 metres", "About 2,000 metres"]),
    ("What is the Great Rift Valley?", "A system of rifts in East Africa", ["A canyon in the USA", "A deep ocean trench", "A fjord system in Norway"]),
    ("What is the Strait of Malacca?", "A sea passage between Malaysia and Indonesia", ["A strait between India and Sri Lanka", "A channel between Japan and Korea", "A narrow between Turkey and Greece"]),
    ("What is the Bosphorus?", "A strait separating European and Asian Istanbul", ["A river in Greece", "A mountain pass in the Caucasus", "A sea inlet in Bulgaria"]),
    ("What is the Dardanelles?", "A strait connecting the Sea of Marmara to the Aegean", ["A river in Turkey", "A mountain range in Greece", "A lake in Bulgaria"]),
    ("What is the geographic term for a narrow piece of land connecting two larger landmasses?", "Isthmus", ["Peninsula", "Strait", "Delta"]),
    ("What is the geographic term for land almost completely surrounded by water?", "Peninsula", ["Island", "Isthmus", "Atoll"]),
    ("What is an atoll?", "A ring-shaped coral island enclosing a lagoon", ["A deep ocean trench", "A type of sand dune", "A mountain plateau"]),
    ("What is the Mekong River?", "A river flowing through Southeast Asia into the South China Sea", ["A river in northern China flowing to the Yellow Sea", "A river in India flowing to the Bay of Bengal", "A river in Myanmar flowing to the Andaman Sea"]),
    ("What is the Yellow River in China called in Chinese?", "Huang He", ["Chang Jiang", "Xi Jiang", "Hai He"]),
    ("What is China's longest river?", "Yangtze (Chang Jiang)", ["Yellow River", "Pearl River", "Mekong"]),
    ("What river forms much of the border between the USA and Mexico?", "Rio Grande", ["Colorado River", "Arkansas River", "Red River"]),
    ("What are the five Great Lakes of North America?", "Superior, Michigan, Huron, Erie, Ontario", ["Superior, Huron, Ontario, Georgia, Erie", "Michigan, Huron, Erie, Ontario, Champlain", "Superior, Michigan, Huron, Baikal, Ontario"]),
    ("What is the largest of the Great Lakes by surface area?", "Lake Superior", ["Lake Huron", "Lake Michigan", "Lake Erie"]),
    ("What is the only Great Lake entirely within the United States?", "Lake Michigan", ["Lake Erie", "Lake Ontario", "Lake Superior"]),
    ("What river carries more water than any other on Earth?", "Amazon", ["Congo", "Nile", "Yangtze"]),
    ("Which river has the world's largest drainage basin?", "Amazon", ["Congo", "Mississippi", "Ob"]),
    ("What is the name of the autonomous region of Greenland?", "Greenland (Kalaallit Nunaat)", ["Faroe Islands", "Svalbard", "Jan Mayen"]),
    ("What country governs Greenland?", "Denmark", ["Canada", "Norway", "Iceland"]),
    ("What is the tallest active geyser system in the world, located in Yellowstone?", "Steamboat Geyser", ["Old Faithful", "Castle Geyser", "Grand Geyser"]),
    ("What is the name of the narrow strip of land between the Pacific and Andes in Chile that is the driest place on Earth?", "Atacama Desert", ["Patagonian Desert", "Altiplano", "Sechura Desert"]),
    ("What is the geographic area known as Oceania?", "Pacific island nations plus Australasia", ["Only Australia and New Zealand", "The entire Pacific Ocean", "South and Southeast Asia only"]),
    ("What is the Kimberley region known for in Australia?", "Remote wilderness and ancient rock formations", ["Wine production", "Tropical tourism resorts", "Wheat farming"]),
    ("What is the Outback?", "Remote arid interior of Australia", ["A national park in New Zealand", "The coastal rainforest of Queensland", "A desert in South Africa"]),
    ("What is the Serengeti?", "A vast grassland ecosystem in Tanzania and Kenya", ["A rainforest in Central Africa", "A desert in southern Africa", "A river delta in West Africa"]),
    ("What is the Okavango Delta?", "An inland river delta in Botswana", ["A coastal delta in Nigeria", "A swamp in South Sudan", "A lake system in Tanzania"]),
    ("What is the geographic name for the southern tip of South America?", "Tierra del Fuego", ["Cape Horn", "Patagonia", "Drake Passage"]),
    ("What is the Drake Passage?", "A body of water between South America and Antarctica", ["A strait between New Zealand and Australia", "A channel between Greenland and Iceland", "A sea between Africa and Madagascar"]),
    ("What is the Caucasus region?", "Mountain range and nations between the Black and Caspian seas", ["A river valley in Russia", "A steppe in Central Asia", "A peninsula in the Mediterranean"]),
    ("What is the Maghreb region?", "Northwest Africa: Morocco, Algeria, Tunisia, Libya, Mauritania", ["West Africa's coastal nations", "The Horn of Africa countries", "Central African nations"]),
    ("What is the Horn of Africa?", "The easternmost peninsula of Africa including Ethiopia, Somalia, Eritrea, Djibouti", ["A cape in South Africa", "The Niger Delta region", "A coastal area of Kenya"]),
    ("What are the BRICS nations?", "Brazil, Russia, India, China, South Africa", ["Britain, Russia, Ireland, Canada, Spain", "Bangladesh, Rwanda, Indonesia, Chile, Singapore", "Bolivia, Romania, Iraq, Cuba, Sweden"]),
    ("What is the geographic difference between the Tropic of Cancer and the Tropic of Capricorn?", "One is in the northern hemisphere, the other in the southern", ["They are at the same latitude", "One marks 0 degrees and one marks 45 degrees", "They divide east from west"]),
    ("What is the Wallace Line?", "A faunal boundary separating Asian and Australian species in Indonesia", ["A political border in Southeast Asia", "An oceanic current in the Pacific", "A mountain ridge in New Guinea"]),
    ("What is the name of the small island nation that is the world's third smallest country?", "Nauru", ["Tuvalu", "Palau", "Marshall Islands"]),
    ("What sea lies between Saudi Arabia and the Horn of Africa?", "Gulf of Aden", ["Red Sea", "Arabian Sea", "Persian Gulf"]),
    ("What is the name of the current political union of 27 European nations?", "European Union", ["Eurozone", "Council of Europe", "NATO"]),
    ("What is the Schengen Area?", "A zone of 27 European countries with no internal border controls", ["The eurozone countries only", "All of NATO", "The former Soviet states"]),
    ("What is the term for the imaginary line at 90 degrees north latitude?", "North Pole", ["Arctic Circle", "Tropic of Cancer", "Prime Meridian"]),
    ("What is the Antarctic Treaty?", "An agreement that Antarctica is used only for peaceful purposes and science", ["A fishing rights agreement for the Southern Ocean", "A climate agreement among polar nations", "A territorial division of Antarctica"]),
    ("What is the name of the world's largest archipelago?", "Indonesian Archipelago", ["Caribbean islands", "Philippine Archipelago", "Malay Archipelago"]),
    ("What is the geographic term for a circular chain of coral islands?", "Atoll", ["Archipelago", "Peninsula", "Delta"]),
    ("What is the term for a fertile area in a desert with water access?", "Oasis", ["Savanna", "Wadi", "Mesa"]),
    ("What is a wadi?", "A dry riverbed in a desert that fills with water during rain", ["A type of desert dune", "A coastal lagoon", "A mountain pass"]),
    ("What is the name for the highest point in each of the seven continents collectively?", "Seven Summits", ["Continental peaks", "Grand Slam summits", "Crown peaks"]),
    ("What is the lowest point on Earth's dry land?", "Dead Sea shore", ["Death Valley", "Qattara Depression", "Danakil Depression"]),
    ("Why is the Dead Sea called 'dead'?", "Its extreme salinity prevents most life from surviving", ["It has no tides", "It was formed by a meteor impact", "It has no outlet rivers"]),
    ("What is the average salinity of the ocean?", "About 3.5 percent", ["About 1 percent", "About 10 percent", "About 0.1 percent"]),
    ("What is the continental shelf?", "The shallow, submerged extension of a continent", ["The boundary between tectonic plates", "The deepest part of the ocean", "The ridge between two continents"]),
    ("What is a delta?", "A landform at the mouth of a river where sediment is deposited", ["A strait between two islands", "A flat highland plateau", "A circular lake formed by a volcano"]),
    ("What is a moraine?", "Accumulated rock and debris deposited by a glacier", ["A type of coastal cliff", "A deep ocean ridge", "A sinkhole in limestone"]),
    ("What is karst topography?", "Landscape formed by dissolving limestone, with caves and sinkholes", ["Volcanic landscape with lava fields", "Coastal landscape with cliffs and arches", "Desert landscape with dunes and mesas"]),
    ("What does GDP stand for in an economic geography context?", "Gross Domestic Product", ["General Development Plan", "Global Demographic Profile", "Geographic Distribution Pattern"]),
    ("What is the term for a body of water almost completely enclosed by land?", "Inland sea", ["Bay", "Gulf", "Lagoon"]),
    ("What is the Sahara's approximate area in square kilometres?", "About 9 million km²", ["About 3 million km²", "About 15 million km²", "About 1 million km²"]),
    ("What is the name given to the boundary where warm and cold air masses meet, causing storms?", "Front", ["Ridge", "Trough", "Isobar"]),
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
                "hint": f"{level.capitalize()} geography question - think carefully.",
                "active": True,
                "createdBy": "seed_geography_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed geography trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing geography Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} geography questions.")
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
        print(f"Wiped {deleted} existing geography questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} geography questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
