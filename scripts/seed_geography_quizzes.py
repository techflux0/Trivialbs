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
    ("What is the largest continent?", "Asia", ["Africa", "Europe", "Antarctica"]),
    ("What is the smallest continent?", "Australia", ["Europe", "Antarctica", "Africa"]),
    ("What is the highest mountain in the world?", "Everest", ["K2", "Kilimanjaro", "Matterhorn"]),
    ("What is the capital of France?", "Paris", ["Lyon", "Marseille", "Nice"]),
    ("What is the capital of the United Kingdom?", "London", ["Edinburgh", "Manchester", "Birmingham"]),
    ("What is the capital of the United States?", "Washington", ["Philadelphia", "Chicago", "Boston"]),
    ("What is the capital of Japan?", "Tokyo", ["Kyoto", "Osaka", "Hiroshima"]),
    ("What is the capital of Australia?", "Canberra", ["Sydney", "Melbourne", "Brisbane"]),
    ("What is the capital of Canada?", "Ottawa", ["Toronto", "Vancouver", "Montreal"]),
    ("What is the capital of Germany?", "Berlin", ["Munich", "Hamburg", "Frankfurt"]),
    ("What is the capital of Italy?", "Rome", ["Milan", "Venice", "Naples"]),
    ("What is the capital of Spain?", "Madrid", ["Barcelona", "Seville", "Valencia"]),
    ("What is the capital of Brazil?", "Brasilia", ["Rio", "Salvador", "Fortaleza"]),
    ("What is the capital of China?", "Beijing", ["Shanghai", "Shenzhen", "Guangzhou"]),
    ("What is the capital of Russia?", "Moscow", ["Petersburg", "Kiev", "Novosibirsk"]),
    ("What is the capital of India?", "Delhi", ["Mumbai", "Kolkata", "Chennai"]),
    ("What continent is Egypt in?", "Africa", ["Asia", "Europe", "Oceania"]),
    ("What continent is Brazil in?", "South America", ["North America", "Southeast Asia", "Western Europe"]),
    ("What continent is Mexico in?", "North America", ["South America", "Southeast Asia", "Western Europe"]),
    ("What is the largest desert in the world?", "Sahara", ["Gobi", "Kalahari", "Atacama"]),
    ("Which country is shaped like a boot?", "Italy", ["Spain", "Greece", "Portugal"]),
    ("What is the largest country in the world by area?", "Russia", ["Canada", "China", "USA"]),
    ("What is the smallest country in the world?", "Vatican", ["Monaco", "Nauru", "Liechtenstein"]),
    ("What line divides Earth into northern and southern hemispheres?", "Equator", ["Meridian", "Ecliptic", "Tropics"]),
    ("What line runs through Greenwich, England, at 0 degrees longitude?", "Prime Meridian", ["The Equator", "Date Line", "Arctic Circle"]),
    ("What ocean lies between the Americas and Europe/Africa?", "Atlantic Ocean", ["Pacific Ocean", "Indian Ocean", "Arctic Ocean"]),
    ("What sea lies between Europe and Africa?", "Mediterranean Sea", ["Red Sea", "Black Sea", "Caspian Sea"]),
    ("What mountain range separates Europe from Asia in Russia?", "Urals", ["Alps", "Caucasus", "Himalayas"]),
    ("What mountain range contains Mount Everest?", "Himalayas", ["Andes", "Alps", "Rockies"]),
    ("What is the largest lake in the world by area?", "Caspian Sea", ["Lake Superior", "Lake Victoria", "Lake Baikal"]),
    ("What is the deepest lake in the world?", "Lake Baikal", ["Lake Tanganyika", "Caspian Sea", "Lake Superior"]),
    ("What river runs through Egypt?", "Nile", ["Congo", "Niger", "Zambezi"]),
    ("What river runs through London?", "Thames", ["Seine", "Rhine", "Danube"]),
    ("What river runs through Paris?", "Seine", ["Rhine", "Loire", "Rhône"]),
    ("What river runs through Egypt and is the longest in Africa?", "Nile", ["Congo", "Zambezi", "Niger"]),
    ("What is the capital of South Africa (administrative)?", "Pretoria", ["Johannesburg", "Durban", "Polokwane"]),
    ("What is the capital of Kenya?", "Nairobi", ["Mombasa", "Kampala", "Kisumu"]),
    ("What is the capital of Argentina?", "Buenos Aires", ["La Paz", "São Paulo", "Santa Cruz"]),
    ("What country contains the Amazon rainforest?", "Brazil", ["Peru", "Colombia", "Venezuela"]),
    ("What is the capital of Greece?", "Athens", ["Thessaloniki", "Sparta", "Corinth"]),
    ("What is the capital of Egypt?", "Cairo", ["Alexandria", "Luxor", "Giza"]),
    ("What is the capital of Mexico?", "Mexico City", ["Ciudad Juárez", "Puerto Vallarta", "Nuevo Laredo"]),
    ("What is the capital of Turkey?", "Ankara", ["Istanbul", "Izmir", "Bursa"]),
    ("What is the capital of Saudi Arabia?", "Riyadh", ["Jeddah", "Mecca", "Medina"]),
    ("What is the capital of Nigeria?", "Abuja", ["Lagos", "Kano", "Ibadan"]),
    ("Which country has the most people in the world?", "India", ["China", "USA", "Indonesia"]),
    ("What is the capital of South Korea?", "Seoul", ["Busan", "Incheon", "Daegu"]),
    ("What is the capital of Portugal?", "Lisbon", ["Porto", "Braga", "Coimbra"]),
    ("What is the tallest mountain in Africa?", "Mount Kilimanjaro", ["Mount Kenya", "Ras Dashen", "Mount Elgon"]),
    ("What is the tallest mountain in North America?", "Denali", ["Logan", "Whitney", "Rainier"]),
    ("What continent is Antarctica?", "Continent", ["Island", "Country", "Glacier"]),
    ("What is the capital of the Netherlands?", "Amsterdam", ["Rotterdam", "Eindhoven", "Utrecht"]),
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
    ("What is the capital of Thailand?", "Bangkok", ["Ayutthaya", "Phuket", "Pattaya"]),
    ("What is the capital of Malaysia?", "Kuala Lumpur", ["George Town", "Johor Bahru", "Kota Kinabalu"]),
    ("What is the capital of the Philippines?", "Manila", ["Cebu", "Davao", "Makati"]),
    ("What island country lies south of India?", "Sri Lanka", ["The Maldives", "The Seychelles", "The Comoros"]),
    ("What island is the world's largest?", "Greenland", ["Sumatra", "Borneo", "Madagascar"]),
    ("What country has the longest coastline in the world?", "Canada", ["Russia", "Australia", "Norway"]),
    ("What is the capital of New Zealand?", "Wellington", ["Auckland", "Christchurch", "Hamilton"]),
    ("What country does the Eiffel Tower belong to?", "France", ["Belgium", "Switzerland", "Luxembourg"]),
    ("In which country would you find the Great Wall?", "China", ["Japan", "Vietnam", "Mongolia"]),
    ("What is the capital of Morocco?", "Rabat", ["Casablanca", "Marrakech", "Fez"]),
    ("What is the capital of Ethiopia?", "Addis Ababa", ["Djibouti City", "Dire Dawa", "Port Sudan"]),
    ("What is the famous river in South America that flows through the Amazon rainforest?", "Amazon", ["Orinoco", "Paraná", "Magdalena"]),
    ("What is the name of the sea between Saudi Arabia and Africa?", "Red Sea", ["Arabian Sea", "Persian Gulf", "Mediterranean Sea"]),
    ("What is the capital of Israel?", "Jerusalem", ["Haifa", "Nazareth", "Eilat"]),
    ("What country has the most natural lakes in the world?", "Canada", ["Russia", "USA", "Finland"]),
    ("What U.S. state is the largest by area?", "Alaska", ["Texas", "California", "Montana"]),
    ("What U.S. state is known as the Sunshine State?", "Florida", ["California", "Hawaii", "Arizona"]),
    ("What U.S. state is known as the Lone Star State?", "Texas", ["California", "Nevada", "Arizona"]),
    ("What European country is divided by the Rhine and Danube rivers?", "Germany", ["France", "Switzerland", "Austria"]),
    ("What strait separates Europe from Africa at Gibraltar?", "Gibraltar", ["Bosporus", "Hormuz", "Malacca"]),
    ("What channel separates England from France?", "English Channel", ["North Sea", "Irish Sea", "Celtic Sea"]),
    ("What is the capital of Vietnam?", "Hanoi", ["Saigon", "Haiphong", "Hue"]),
    ("What is the capital of Iran?", "Tehran", ["Isfahan", "Shiraz", "Mashhad"]),
    ("What is the capital of Iraq?", "Baghdad", ["Basra", "Mosul", "Erbil"]),
    ("What is the capital of Colombia?", "Bogotá", ["Medellín", "Cali", "Cartagena"]),
    ("What is the capital of Peru?", "Lima", ["Cusco", "Arequipa", "Trujillo"]),
    ("What is the capital of Chile?", "Santiago", ["Valparaíso", "Concepción", "Antofagasta"]),
    ("What peninsula do Spain and Portugal share?", "Iberian Peninsula", ["Balkan Peninsula", "Scandinavian Peninsula", "Italian Peninsula"]),
    ("What is the capital of Finland?", "Helsinki", ["Tampere", "Turku", "Espoo"]),
    ("What volcano famously destroyed Pompeii?", "Vesuvius", ["Etna", "Stromboli", "Santorini"]),
    ("What is the name of the narrow strip of land connecting North and South America?", "Panama", ["Tehuantepec", "Yucatan", "Magellan"]),
    ("What is the largest country in South America?", "Brazil", ["Argentina", "Peru", "Colombia"]),
    ("What ocean lies to the east of Africa?", "Indian Ocean", ["Atlantic Ocean", "Pacific Ocean", "Arctic Ocean"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What is the capital of Kazakhstan?", "Astana", ["Almaty", "Shymkent", "Karaganda"]),
    ("What is the capital of Myanmar?", "Naypyidaw", ["Yangon", "Mandalay", "Bago"]),
    ("What is the capital of Sri Lanka (executive)?", "Kotte", ["Colombo", "Kandy", "Galle"]),
    ("What African country has the largest population?", "Nigeria", ["Ethiopia", "Egypt", "Tanzania"]),
    ("What is the longest river in South America?", "Amazon", ["Paraná", "Orinoco", "Magdalena"]),
    ("What is the tallest mountain in South America?", "Aconcagua", ["Huascarán", "Chimborazo", "Cotopaxi"]),
    ("What is the tallest mountain in Europe?", "Mont Blanc", ["Monte Rosa", "Mount Olympus", "Mount Etna"]),
    ("What is the driest non-polar desert on Earth?", "Atacama", ["Sahara", "Gobi", "Arabian"]),
    ("What is the largest country in Africa by area?", "Algeria", ["Chad", "Sudan", "Libya"]),
    ("What is the most populous country in Africa?", "Nigeria", ["Ethiopia", "Egypt", "Tanzania"]),
    ("What body of water does the Panama Canal connect?", "Pacific and Atlantic oceans", ["Pacific and Indian oceans", "Caribbean and Mediterranean seas", "Atlantic and Arctic oceans"]),
    ("What is the smallest country in South America?", "Suriname", ["Uruguay", "Guyana", "Ecuador"]),
    ("What is the capital of Bangladesh?", "Dhaka", ["Chittagong", "Khulna", "Rajshahi"]),
    ("What is the capital of Nepal?", "Kathmandu", ["Pokhara", "Bhaktapur", "Lalitpur"]),
    ("What is the capital of Afghanistan?", "Kabul", ["Kandahar", "Herat", "Mazar-i-Sharif"]),
    ("What is the most populous city in the world?", "Tokyo", ["Delhi", "Shanghai", "Beijing"]),
    ("What is the highest navigable lake in the world?", "Lake Titicaca", ["Lake Baikal", "Lake Tanganyika", "Qinghai Lake"]),
    ("What is the capital of Bolivia (seat of government)?", "La Paz", ["Santa Cruz", "El Alto", "Puerto Suárez"]),
    ("What is the capital of Paraguay?", "Asunción", ["Luque", "Encarnación", "Concepción"]),
    ("What is the capital of Uruguay?", "Montevideo", ["Salto", "Paysandú", "Colonia"]),
    ("What is the capital of Ecuador?", "Quito", ["Guayaquil", "Cuenca", "Ambato"]),
    ("What is the capital of Venezuela?", "Caracas", ["Maracaibo", "Valencia", "Barquisimeto"]),
    ("What country has the most volcanoes?", "Indonesia", ["Japan", "USA", "Russia"]),
    ("What is the largest river in Europe by discharge?", "Volga", ["Rhine", "Danube", "Dnieper"]),
    ("What is the longest river in Europe?", "Volga", ["Rhine", "Danube", "Don"]),
    ("What is the smallest country in Africa?", "Seychelles", ["Comoros", "Djibouti", "Mauritius"]),
    ("What is the capital of Tanzania?", "Dodoma", ["Mwanza", "Zanzibar", "Arusha"]),
    ("What is the capital of Ghana?", "Accra", ["Kumasi", "Tamale", "Takoradi"]),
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
    ("What is the capital of Sudan?", "Khartoum", ["Omdurman", "Nyala", "Kassala"]),
    ("What is the capital of Libya?", "Tripoli", ["Benghazi", "Misrata", "Sabha"]),
    ("What is the capital of Tunisia?", "Tunis", ["Sfax", "Sousse", "Bizerte"]),
    ("What is the capital of Algeria?", "Algiers", ["Oran", "Constantine", "Annaba"]),
    ("What is the capital of Jordan?", "Amman", ["Zarqa", "Irbid", "Aqaba"]),
    ("What is the capital of Lebanon?", "Beirut", ["Tripoli", "Sidon", "Tyre"]),
    ("What is the capital of Syria?", "Damascus", ["Aleppo", "Homs", "Hama"]),
    ("What is the capital of Oman?", "Muscat", ["Salalah", "Sohar", "Nizwa"]),
    ("What is the capital of the UAE?", "Abu Dhabi", ["Al Ain", "Kuwait City", "Fujairah City"]),
    ("What is the capital of Kuwait?", "Kuwait City", ["Al Ahmadi", "Al Jahra", "Abu Halifa"]),
    ("What is the capital of Qatar?", "Doha", ["Wakrah", "Rayyan", "Mesaieed"]),
    ("What is the capital of Bahrain?", "Manama", ["Muharraq", "Riffa", "Sitra"]),
    ("What is the capital of Georgia (country)?", "Tbilisi", ["Kutaisi", "Batumi", "Rustavi"]),
    ("What is the capital of Armenia?", "Yerevan", ["Gyumri", "Vanadzor", "Vagharshapat"]),
    ("What is the capital of Azerbaijan?", "Baku", ["Ganja", "Sumqayit", "Lankaran"]),
    ("What is the capital of Uzbekistan?", "Tashkent", ["Samarkand", "Namangan", "Andijan"]),
    ("What is the capital of Mongolia?", "Ulaanbaatar", ["Erdenet", "Darkhan", "Choibalsan"]),
    ("What is the capital of North Korea?", "Pyongyang", ["Hamhung", "Chongjin", "Wonsan"]),
    ("What is the capital of Cambodia?", "Phnom Penh", ["Siem Reap", "Kampong Cham", "Kampong Thom"]),
    ("What is the capital of Laos?", "Vientiane", ["Thakhek", "Savannakhet", "Pakse"]),
    ("What is the largest city in Southeast Asia?", "Jakarta", ["Bangkok", "Manila", "Hanoi"]),
    ("What is the largest city in Australia?", "Sydney", ["Melbourne", "Brisbane", "Perth"]),
    ("What is the capital of Papua New Guinea?", "Port Moresby", ["Port Vila", "Mount Hagen", "Port Louis"]),
    ("What ocean is between Africa and Australia?", "Indian Ocean", ["Pacific Ocean", "Atlantic Ocean", "Southern Ocean"]),
    ("What are the five Nordic countries?", "Denmark, Finland, Iceland, Norway, Sweden", ["Denmark, Estonia, Finland, Norway, Latvia", "Denmark, Finland, Germany, Norway, Sweden", "Finland, Iceland, Latvia, Norway, Sweden"]),
    ("What is the capital of Iceland?", "Reykjavik", ["Akureyri", "Keflavik", "Selfoss"]),
    ("What is the capital of Ireland?", "Dublin", ["Cork", "Galway", "Limerick"]),
    ("What is the capital of Croatia?", "Zagreb", ["Split", "Dubrovnik", "Rijeka"]),
    ("What is the capital of Serbia?", "Belgrade", ["Subotica", "Niš", "Kragujevac"]),
    ("What is the capital of Slovakia?", "Bratislava", ["Košice", "Prešov", "Žilina"]),
    ("What is the capital of Slovenia?", "Ljubljana", ["Maribor", "Celje", "Kranj"]),
    ("What is the capital of Bosnia and Herzegovina?", "Sarajevo", ["Zenica", "Mostar", "Tuzla"]),
    ("What is the capital of Albania?", "Tirana", ["Durrës", "Vlorë", "Shkodër"]),
    ("What is the capital of North Macedonia?", "Skopje", ["Bitola", "Ohrid", "Kumanovo"]),
    ("What is the capital of Montenegro?", "Podgorica", ["Nikšić", "Budva", "Kotor"]),
    ("What is the capital of Kosovo?", "Pristina", ["Prizren", "Peja", "Gjakova"]),
    ("What is the capital of Moldova?", "Chișinău", ["Tiraspol", "Bălți", "Bender"]),
    ("What is the capital of Belarus?", "Minsk", ["Homel", "Brest", "Hrodna"]),
    ("What is the capital of Latvia?", "Riga", ["Daugavpils", "Jelgava", "Jūrmala"]),
    ("What is the capital of Lithuania?", "Vilnius", ["Kaunas", "Klaipėda", "Šiauliai"]),
    ("What is the capital of Estonia?", "Tallinn", ["Tartu", "Narva", "Pärnu"]),
    ("What is the capital of Luxembourg?", "Luxembourg", ["Esch-sur-Alzette", "Differdange", "Dudelange"]),
    ("What is the capital of Malta?", "Valletta", ["Birkirkara", "Mosta", "Qormi"]),
    ("What is the capital of Cyprus?", "Nicosia", ["Limassol", "Larnaca", "Paphos"]),
    ("What is the Tropic of Capricorn?", "Latitude of about 23.5 degrees south", ["Latitude of about 23.5 degrees north", "Latitude of about 90 degrees south", "Longitude of about 23.5 degrees west"]),
    ("What is the Arctic Circle?", "Latitude of about 66.5 degrees north", ["Latitude of about 90 degrees north", "Latitude of about 66.5 degrees south", "Longitude of about 66.5 degrees east"]),
    ("What is the International Date Line?", "Meridian near 180 degrees longitude", ["Meridian near 0 degrees longitude", "Parallel near 0 degrees latitude", "Parallel near 66.5 degrees north"]),
    ("What straits connect the Black Sea to the Sea of Marmara?", "Bosphorus", ["Dardanelles", "Gibraltar", "Messina"]),
    ("What is the capital of Cuba?", "Havana", ["Cienfuegos", "Camagüey", "Holguín"]),
    ("What is the capital of Jamaica?", "Kingston", ["Portmore", "Mandeville", "Negril"]),
    ("What is the capital of Haiti?", "Port-au-Prince", ["Cap-Haïtien", "Gonaïves", "Delmas"]),
    ("What is the capital of the Dominican Republic?", "Santo Domingo", ["La Romana", "Puerto Plata", "Punta Cana"]),
    ("What is the capital of Guatemala?", "Guatemala City", ["Antigua Guatemala", "Puerto Barrios", "San Marcos"]),
    ("What is the capital of Honduras?", "Tegucigalpa", ["Choloma", "Comayagua", "Choluteca"]),
    ("What is the capital of El Salvador?", "San Salvador", ["Santa Ana", "Santa Tecla", "San Miguel"]),
    ("What is the capital of Nicaragua?", "Managua", ["León", "Granada", "Masaya"]),
    ("What is the capital of Costa Rica?", "San José", ["Puerto Limón", "Santa Cruz", "San Ramón"]),
    ("What is the capital of Panama?", "Panama City", ["San Miguelito", "Puerto Armuelles", "La Chorrera"]),
    ("What famous canal connects the Atlantic and Pacific in Central America?", "Panama Canal", ["Suez Canal", "Kiel Canal", "Erie Canal"]),
    ("What famous canal connects the Mediterranean and Red seas?", "Suez Canal", ["Panama Canal", "Kiel Canal", "Corinth Canal"]),
    ("What is the capital of Singapore?", "Singapore", ["Jurong", "Tampines", "Woodlands"]),
    ("What is the capital of Brunei Darussalam?", "Bandar Seri Begawan", ["Bandar Seri Iskandar", "Bandar Baru Bangi", "Bandar Sri Damansara"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is the capital of Timor-Leste (East Timor)?", "Dili", ["Baucau", "Maliana", "Suai"]),
    ("What is the capital of Brunei?", "Bandar Seri Begawan", ["Bandar Seri Iskandar", "Bandar Baru Bangi", "Bandar Sri Damansara"]),
    ("What is the capital of Bhutan?", "Thimphu", ["Paro", "Punakha", "Phuentsholing"]),
    ("What is the capital of Maldives?", "Malé", ["Hithadhoo", "Kulhudhuffushi", "Fuvahmulah"]),
    ("What is the capital of Turkmenistan?", "Ashgabat", ["Türkmenabat", "Mary", "Balkanabat"]),
    ("What is the capital of Tajikistan?", "Dushanbe", ["Khujand", "Kulob", "Qurghonteppa"]),
    ("What is the capital of Kyrgyzstan?", "Bishkek", ["Osh", "Jalal-Abad", "Karakol"]),
    ("What is the capital of Uzbekistan's second largest city?", "Samarkand", ["Namangan", "Andijan", "Nukus"]),
    ("What is the exclave of Azerbaijan, geographically separated from the main territory?", "Nakhchivan", ["Nagorno-Karabakh", "Absheron", "Shirvan"]),
    ("What country completely surrounds Lesotho?", "South Africa", ["South Sudan", "Ivory Coast", "Sierra Leone"]),
    ("What country completely surrounds San Marino?", "Italy", ["France", "Switzerland", "Austria"]),
    ("What country completely surrounds Vatican City?", "Italy", ["France", "Switzerland", "Austria"]),
    ("What is the Malay Archipelago's largest island?", "Borneo", ["Sumatra", "Java", "Sulawesi"]),
    ("What is the southernmost capital city in the world?", "Wellington", ["Canberra", "Montevideo", "Santiago"]),
    ("What is the northernmost capital city in the world?", "Reykjavik", ["Oslo", "Helsinki", "Nuuk"]),
    ("What is the highest capital city in the world?", "La Paz", ["Addis Ababa", "Mexico City", "San José"]),
    ("What is the most densely populated country in the world?", "Monaco", ["Singapore", "Bahrain", "Vatican"]),
    ("What is the least densely populated country in the world?", "Mongolia", ["Namibia", "Australia", "Iceland"]),
    ("What is the longest mountain range in the world?", "Andes", ["Himalayas", "Rockies", "Alps"]),
    ("What is the world's longest mountain range including underwater ranges?", "Mid-Ocean Ridge", ["Andes Mountains", "Rocky Mountains", "Ural Mountains"]),
    ("What is the deepest point in the ocean?", "Mariana Trench", ["Kermadec Trench", "Java Trench", "Tonga Trench"]),
    ("In which ocean is the Mariana Trench located?", "Pacific Ocean", ["Atlantic Ocean", "Indian Ocean", "Arctic Ocean"]),
    ("What is the name of the supercontinent that existed 300 million years ago?", "Pangaea", ["Gondwana", "Laurasia", "Rodinia"]),
    ("What two continents did Pangaea split into first?", "Laurasia and Gondwana", ["Europe and Africa", "Europe and Australia", "Eurasia and Antarctica"]),
    ("What is the largest active volcano in the world?", "Mauna Loa", ["Mount Etna", "Mount Kilimanjaro", "Mount Vesuvius"]),
    ("What is the 'Ring of Fire'?", "Volcanic belt around the Pacific", ["Desert chain across northern Africa", "Ridge system beneath the Atlantic", "Polar ice ring around Antarctica"]),
    ("What is the Sahel?", "Semiarid zone south of Sahara", ["A river in West Africa", "Mountain range in North Africa", "A coastal strip of Tunisia"]),
    ("What is the world's largest swamp?", "Pantanal", ["Sundarbans", "Okavango", "Everglades"]),
    ("What is the world's largest wetland?", "Pantanal", ["Sundarbans", "Everglades", "Okavango"]),
    ("What is the largest bay in the world by area?", "Hudson Bay", ["Baffin Bay", "Chesapeake Bay", "Botany Bay"]),
    ("What is the largest gulf in the world?", "Gulf of Mexico", ["The Persian Gulf", "Bay of Bengal", "Gulf of Guinea"]),
    ("What is the second largest ocean?", "Atlantic Ocean", ["Indian Ocean", "Arctic Ocean", "Southern Ocean"]),
    ("What is the Fertile Crescent?", "A historic Middle Eastern farming region", ["A coastal area of West Africa", "An island chain in the Pacific", "A mountain zone in Central Asia"]),
    ("What tectonic event causes the Himalayan mountains to keep growing?", "Indian Plate colliding with Eurasia", ["African Plate drifting from Eurasia", "Pacific Plate subducting under Asia", "Arabian Plate rotating against Africa"]),
    ("What is the name of the process where tectonic plates move apart?", "Divergence", ["Convergence", "Subduction", "Transform"]),
    ("What is the process where one tectonic plate moves under another?", "Subduction", ["Divergence", "Obduction", "Accretion"]),
    ("What is a fjord?", "A narrow glacial inlet", ["A flat grassy plain", "A deep underground river", "A volcanic crater lake"]),
    ("What country has the most fjords?", "Norway", ["Canada", "Iceland", "Finland"]),
    ("What is the name of the oceanic current that warms Western Europe?", "Gulf Stream", ["Humboldt Current", "Benguela Current", "Labrador Current"]),
    ("What current off Peru's coast is associated with El Niño?", "Humboldt", ["Benguela", "Labrador", "Kuroshio"]),
    ("El Niño is characterised by what change in the Pacific Ocean?", "Warming of eastern Pacific", ["Cooling of eastern Pacific", "Drying of Indian Ocean", "Freezing of Arctic waters"]),
    ("What is the name of the cold desert occupying much of southern Argentina and Chile?", "Patagonian Desert", ["Atacama Desert", "Monte Desert", "Sechura Desert"]),
    ("What is the Deccan Plateau?", "Elevated plain in southern India", ["A highland in southern China", "A desert plateau in Pakistan", "Volcanic island chain in Indonesia"]),
    ("What is the Tibetan Plateau often called?", "Roof of the World", ["Spine of the Continent", "High Steppe of Asia", "Frozen Plain of Asia"]),
    ("What is the average elevation of the Tibetan Plateau?", "About 4,500 metres", ["About 1,000 metres", "About 8,000 metres", "About 2,000 metres"]),
    ("What is the Great Rift Valley?", "A rift system in Africa", ["A canyon in the USA", "A deep Atlantic Ocean trench", "A fjord system in Norway"]),
    ("What is the Strait of Malacca?", "A sea passage between Malaysia and Indonesia", ["A strait between India and Sri Lanka", "A channel between Japan and South Korea", "A narrow passage between Turkey and Greece"]),
    ("What is the Bosphorus?", "A strait running through Istanbul", ["A river in northern Greece", "A mountain pass in Georgia", "A sea inlet in Bulgaria"]),
    ("What is the Dardanelles?", "A strait to the Aegean", ["A river in northern Turkey", "A mountain range in Greece", "A large lake in Bulgaria"]),
    ("What is the geographic term for a narrow piece of land connecting two larger landmasses?", "Isthmus", ["Peninsula", "Strait", "Delta"]),
    ("What is the geographic term for land almost completely surrounded by water?", "Peninsula", ["Island", "Isthmus", "Atoll"]),
    ("What is an atoll?", "A circular coral island", ["A deep ocean trench", "A tall sand dune", "A high mountain plateau"]),
    ("What is the Mekong River?", "A river through Southeast Asia to the South China Sea", ["A river in northern China flowing to the Yellow Sea", "A river in India flowing to the Bay of Bengal", "A long river in Myanmar flowing to the Andaman Sea"]),
    ("What is the Yellow River in China called in Chinese?", "Huang He", ["Chang Jiang", "Xi Jiang", "Hai He"]),
    ("What is China's longest river?", "Yangtze", ["Mekong", "Amur", "Tarim"]),
    ("What river forms much of the border between the USA and Mexico?", "Rio Grande", ["Colorado River", "Arkansas River", "Red River"]),
    ("What are the five Great Lakes of North America?", "Superior, Michigan, Huron, Erie, Ontario", ["Superior, Huron, Ontario, Georgia, Erie", "Michigan, Huron, Erie, Ontario, Champlain", "Superior, Michigan, Huron, Baikal, Ontario"]),
    ("What is the largest of the Great Lakes by surface area?", "Lake Superior", ["Lake Huron", "Lake Michigan", "Lake Erie"]),
    ("What is the only Great Lake entirely within the United States?", "Lake Michigan", ["Lake Erie", "Lake Ontario", "Lake Superior"]),
    ("What river carries more water than any other on Earth?", "Amazon", ["Congo", "Nile", "Yangtze"]),
    ("Which river has the world's largest drainage basin?", "Amazon", ["Congo", "Mississippi", "Ob"]),
    ("What is the name of the autonomous region of Greenland?", "Greenland", ["Faroes", "Svalbard", "Åland"]),
    ("What country governs Greenland?", "Denmark", ["Canada", "Norway", "Iceland"]),
    ("What is the tallest active geyser system in the world, located in Yellowstone?", "Steamboat Geyser", ["Old Faithful", "Castle Geyser", "Grand Geyser"]),
    ("What is the name of the narrow strip of land between the Pacific and Andes in Chile that is the driest place on Earth?", "Atacama", ["Patagonia", "Altiplano", "Sechura"]),
    ("What is the geographic area known as Oceania?", "Pacific island nations plus Australasia", ["Only Australia and New Zealand", "The entire Pacific Ocean basin", "South and Southeast Asia only"]),
    ("What is the Kimberley region known for in Australia?", "Wilderness", ["Winemaking", "Glaciers", "Wheat"]),
    ("What is the Outback?", "Remote arid interior of Australia", ["A national park in Canada", "The coastal rainforest of Queensland", "A desert in South Africa"]),
    ("What is the Serengeti?", "A grassland ecosystem in Tanzania", ["A rainforest in Central Africa", "A desert in southern Africa", "A delta in West Africa"]),
    ("What is the Okavango Delta?", "An inland delta in Botswana", ["A coastal delta in Nigeria", "A swamp in South Sudan", "A lake system in Tanzania"]),
    ("What is the geographic name for the southern tip of South America?", "Tierra del Fuego", ["Strait of Magellan", "Gulf of Penas", "Isla de Chiloé"]),
    ("What is the Drake Passage?", "A passage between South America and Antarctica", ["A strait between New Zealand and Australia", "A channel between Greenland and northern Canada", "A sea between mainland Africa and Madagascar"]),
    ("What is the Caucasus region?", "Mountain region between two seas", ["A river valley in Russia", "A steppe in Central Asia", "A peninsula in the Mediterranean"]),
    ("What is the Maghreb region?", "Northwest African nations", ["West African nations", "Central African nations", "East African nations"]),
    ("What is the Horn of Africa?", "Africa's easternmost peninsula including Somalia", ["A cape in South Africa", "The Niger Delta coastal region", "A coastal area of Kenya"]),
    ("What are the BRICS nations?", "Brazil, Russia, India, China, South Africa", ["Britain, Russia, Ireland, Canada, New Zealand", "Bangladesh, Rwanda, Indonesia, Chile, Sri Lanka", "Bolivia, Romania, Iraq, Cuba, Costa Rica"]),
    ("What is the geographic difference between the Tropic of Cancer and the Tropic of Capricorn?", "One lies north, the other south", ["They are at the same latitude", "One marks 0, one marks 45", "They both divide east from west"]),
    ("What is the Wallace Line?", "A faunal boundary through Indonesian islands", ["A political border in Southeast Asia", "An oceanic current in the Pacific", "A mountain ridge in New Guinea"]),
    ("What is the name of the small island nation that is the world's third smallest country?", "Nauru", ["Tuvalu", "Palau", "Kiribati"]),
    ("What sea lies between Saudi Arabia and the Horn of Africa?", "Gulf of Aden", ["Gulf of Oman", "Gulf of Suez", "Gulf of Guinea"]),
    ("What is the name of the current political union of 27 European nations?", "EU", ["Eurozone", "NATO", "ASEAN"]),
    ("What is the Schengen Area?", "A zone without internal borders", ["Only the eurozone member countries", "All the NATO member states", "All the former Soviet states"]),
    ("What is the term for the imaginary line at 90 degrees north latitude?", "North Pole", ["Arctic Circle", "South Pole", "Prime Meridian"]),
    ("What is the Antarctic Treaty?", "An agreement for peaceful scientific use", ["A fishing rights agreement for Antarctica", "A climate agreement among polar nations", "A territorial division of the Antarctic"]),
    ("What is the name of the world's largest archipelago?", "Indonesian Archipelago", ["Caribbean islands", "Philippine Archipelago", "Malay Archipelago"]),
    ("What is the geographic term for a circular chain of coral islands?", "Atoll", ["Archipelago", "Peninsula", "Delta"]),
    ("What is the term for a fertile area in a desert with water access?", "Oasis", ["Savanna", "Wadi", "Mesa"]),
    ("What is a wadi?", "A dry riverbed", ["A desert dune", "A coastal lagoon", "A mountain pass"]),
    ("What is the name for the highest point in each of the seven continents collectively?", "Seven Summits", ["Continental peaks", "Grand Slam", "Crown peaks"]),
    ("What is the lowest point on Earth's dry land?", "Dead Sea", ["Death Valley", "Qattara Depression", "Danakil Depression"]),
    ("Why is the Dead Sea called 'dead'?", "Extreme salinity prevents most life", ["It has no tidal movement", "A meteor impact formed it", "It has no outlet rivers"]),
    ("What is the average salinity of the ocean?", "About 3.5 percent", ["About 1 percent", "About 10 percent", "About 0.1 percent"]),
    ("What is the continental shelf?", "The submerged edge of continents", ["The boundary between tectonic plates", "The deepest part of oceans", "The ridge between two continents"]),
    ("What is a delta?", "Sediment deposits at river mouths", ["A strait between two islands", "A broad flat highland plateau", "A circular volcanic crater lake"]),
    ("What is a moraine?", "Debris deposited by glaciers", ["A tall coastal cliff", "A deep ocean ridge", "A sinkhole in limestone"]),
    ("What is karst topography?", "Limestone landscape with caves and sinkholes", ["Volcanic landscape with lava and craters", "Coastal landscape with cliffs and arches", "Desert landscape with dunes and mesas"]),
    ("What does GDP stand for in an economic geography context?", "Gross Domestic Product", ["General Development Plan", "Global Demographic Profile", "Geographic Distribution Pattern"]),
    ("What is the term for a body of water almost completely enclosed by land?", "Inland sea", ["Open bay", "Broad gulf", "Coastal lagoon"]),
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