#!/usr/bin/env python3
"""Seed 300 FOOD trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/food/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_food_quizzes.py --service service.json --dry-run
    python scripts/seed_food_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "food"
CATEGORY_NAME = "Food"
SHUFFLE_SEED = 20241003

EASY: List[Tuple[str, str, List[str]]] = [
    ("What fruit is known as the 'king of fruits' in Southeast Asia?", "Durian", ["Mango", "Jackfruit", "Rambutan"]),
    ("What is the main ingredient in guacamole?", "Avocado", ["Tomato", "Lime", "Onion"]),
    ("What type of pasta is shaped like small rice grains?", "Orzo", ["Risotto", "Couscous", "Farfalle"]),
    ("What country is sushi originally from?", "Japan", ["China", "Korea", "Thailand"]),
    ("What is the primary ingredient in hummus?", "Chickpeas", ["Lentils", "Black beans", "Edamame"]),
    ("What fruit is used to make wine?", "Grapes", ["Apples", "Pears", "Plums"]),
    ("What is the name of the bread used in a BLT sandwich?", "Toast", ["Focaccia", "Baguette", "Ciabatta"]),
    ("What dairy product is made by churning cream?", "Butter", ["Cheese", "Yogurt", "Sour cream"]),
    ("What spice gives turmeric its yellow color?", "Curcumin", ["Saffron", "Beta-carotene", "Annatto"]),
    ("What is the national dish of Italy, according to many?", "Pizza", ["Pasta", "Risotto", "Osso buco"]),
    ("What type of egg dish is made by folding eggs over a filling?", "Omelette", ["Frittata", "Quiche", "Soufflé"]),
    ("What is the main ingredient in a traditional Caesar salad dressing?", "Anchovies", ["Parmesan cheese", "Lemon juice", "Garlic"]),
    ("What fruit is used to make orange marmalade?", "Bitter oranges", ["Sweet oranges", "Tangerines", "Clementines"]),
    ("What grain is used to make porridge in Scotland?", "Oats", ["Barley", "Wheat", "Rye"]),
    ("What is the green vegetable used in sushi rolls?", "Cucumber", ["Celery", "Zucchini", "Asparagus"]),
    ("What is the name of the Japanese fermented soybean paste used in soups?", "Miso", ["Shoyu", "Dashi", "Ponzu"]),
    ("What nut is used to make Nutella?", "Hazelnuts", ["Almonds", "Peanuts", "Cashews"]),
    ("What vegetable is the main ingredient in coleslaw?", "Cabbage", ["Lettuce", "Kale", "Brussels sprouts"]),
    ("What fruit does ketchup traditionally come from?", "Tomatoes", ["Apples", "Red peppers", "Plums"]),
    ("What is the most popular pizza topping in the United States?", "Pepperoni", ["Mushrooms", "Extra cheese", "Sausage"]),
    ("What country invented the croissant?", "Austria", ["France", "Switzerland", "Belgium"]),
    ("What is the traditional French bread used in a sandwich called?", "Baguette", ["Brioche", "Croissant", "Pain de campagne"]),
    ("What sweet spread is made from peanuts?", "Peanut butter", ["Almond butter", "Sunflower butter", "Cashew butter"]),
    ("What is the main ingredient in French onion soup?", "Onions", ["Beef broth", "Gruyère cheese", "White wine"]),
    ("What is the name of the Indian bread cooked in a tandoor oven?", "Naan", ["Roti", "Chapati", "Paratha"]),
    ("What flavoring is used in candy canes?", "Peppermint", ["Spearmint", "Vanilla", "Cinnamon"]),
    ("What is the main ingredient in a traditional cheesecake?", "Cream cheese", ["Ricotta", "Mascarpone", "Cottage cheese"]),
    ("What vegetable is used to make sauerkraut?", "Cabbage", ["Cucumbers", "Beets", "Turnips"]),
    ("What type of milk is traditionally used to make mozzarella?", "Buffalo milk", ["Cow milk", "Goat milk", "Sheep milk"]),
    ("What is the main ingredient in a Margherita pizza?", "Tomato and mozzarella", ["Pepperoni and mozzarella", "Olives and feta", "Ham and pineapple"]),
    ("What is the main ingredient in chocolate?", "Cacao", ["Sugar", "Milk", "Vanilla"]),
    ("What is the national dish of Spain according to many?", "Paella", ["Tapas", "Gazpacho", "Tortilla española"]),
    ("What type of mushroom is used in a traditional beef stroganoff?", "Mushrooms", ["Morels", "Porcini", "Chanterelles"]),
    ("What is the name of the sauce used in eggs Benedict?", "Hollandaise", ["Béarnaise", "Velouté", "Beurre blanc"]),
    ("What is a traditional Japanese rice wine called?", "Sake", ["Shochu", "Mirin", "Umeshu"]),
    ("What is the name of the Italian dessert made with espresso and ladyfingers?", "Tiramisu", ["Panna cotta", "Cannoli", "Zabaglione"]),
    ("What type of bean is used in a traditional chili con carne?", "Kidney beans", ["Pinto beans", "Black beans", "Navy beans"]),
    ("What is the name of the Mexican dip made with avocado?", "Guacamole", ["Salsa", "Pico de gallo", "Queso"]),
    ("What is the main ingredient in a traditional Greek salad?", "Feta cheese", ["Olives", "Tomatoes", "Cucumbers"]),
    ("What fruit is used to make cranberry sauce?", "Cranberries", ["Lingonberries", "Bilberries", "Gooseberries"]),
    ("What is the name of the traditional Japanese noodle soup with pork broth?", "Ramen", ["Udon", "Soba", "Pho"]),
    ("What is the primary ingredient in a traditional Caprese salad?", "Tomatoes and mozzarella", ["Avocado and cheese", "Olives and feta", "Arugula and parmesan"]),
    ("What is the name of the orange root vegetable often eaten raw or cooked?", "Carrot", ["Sweet potato", "Parsnip", "Turnip"]),
    ("What is the difference between jam and jelly?", "Jam contains fruit pieces, jelly is clear", ["Jelly contains fruit, jam is clear", "They are the same", "Jam is sweeter than jelly"]),
    ("What type of cheese is used on a traditional French onion soup?", "Gruyère", ["Emmental", "Comté", "Raclette"]),
    ("What is the name of the Korean fermented cabbage dish?", "Kimchi", ["Doenjang", "Gochujang", "Japchae"]),
    ("What spice is known as 'red gold' for its high price?", "Saffron", ["Cardamom", "Vanilla", "Truffles"]),
    ("What type of pastry is a croissant?", "Laminated pastry", ["Choux pastry", "Shortcrust pastry", "Filo pastry"]),
    ("What is the main ingredient in tzatziki?", "Yogurt and cucumber", ["Tahini and lemon", "Feta and olives", "Garlic and olive oil"]),
    ("What is the name of the French dish of snails cooked with garlic butter?", "Escargot", ["Coq au vin", "Bouillabaisse", "Ratatouille"]),
    ("What is the name of the Jewish bread eaten on the Sabbath?", "Challah", ["Matzo", "Pita", "Babka"]),
    ("What drink is made from fermented apple juice?", "Cider", ["Perry", "Mead", "Kombucha"]),
    ("What is the name of the starchy flour made from cassava root?", "Tapioca", ["Arrowroot", "Cornstarch", "Sago"]),
    ("What is the primary fat used in Italian cooking?", "Olive oil", ["Butter", "Lard", "Sunflower oil"]),
    ("What is the name of the Mexican tortilla soup?", "Sopa de tortilla", ["Pozole", "Menudo", "Caldo de res"]),
    ("What is the main filling in a traditional Cornish pasty?", "Beef, potato, and swede", ["Chicken and mushroom", "Lamb and onion", "Pork and apple"]),
    ("What vegetable is the key ingredient in a Waldorf salad?", "Apple", ["Walnuts", "Celery", "Mayonnaise"]),
    ("What is the Italian term for a very strong, small cup of coffee?", "Espresso", ["Ristretto", "Lungo", "Macchiato"]),
    ("What type of bread is traditionally used for a hot dog?", "Enriched bun", ["Brioche", "Kaiser roll", "Hoagie roll"]),
    ("What ingredient makes a sourdough bread rise?", "Wild yeast and bacteria", ["Commercial yeast", "Baking powder", "Baking soda"]),
    ("What is the name of the French dish slow-cooked with white beans and meat?", "Cassoulet", ["Pot-au-feu", "Blanquette de veau", "Daube"]),
    ("What is the name of the thick sauce made from sesame seeds?", "Tahini", ["Hummus", "Baba ganoush", "Harissa"]),
    ("What is the most common type of rice used in risotto?", "Arborio", ["Jasmine", "Basmati", "Carnaroli"]),
    ("What country produces the most coffee in the world?", "Brazil", ["Colombia", "Vietnam", "Ethiopia"]),
    ("What is the name of the Italian cured meat made from pork belly?", "Pancetta", ["Prosciutto", "Bresaola", "Guanciale"]),
    ("What is the main ingredient in a traditional apple crumble topping?", "Oats and butter", ["Breadcrumbs", "Flour only", "Crushed biscuits"]),
    ("What is the name of the Spanish cold tomato soup?", "Gazpacho", ["Salmorejo", "Porra", "Ajo blanco"]),
    ("What is the traditional Scottish haggis made from?", "Sheep's offal, oatmeal, and spices", ["Beef and barley", "Pork and potatoes", "Venison and herbs"]),
    ("What is the name of the hard Italian cheese often grated over pasta?", "Parmesan", ["Pecorino", "Grana Padano", "Asiago"]),
    ("What cooking method involves submerging food in hot oil?", "Deep frying", ["Sautéing", "Stir-frying", "Shallow frying"]),
    ("What type of cuisine uses the five-spice blend of star anise, cloves, cinnamon, Sichuan pepper, and fennel?", "Chinese", ["Vietnamese", "Thai", "Japanese"]),
    ("What is the name of the bread used in a traditional Bánh mì sandwich?", "Baguette", ["Rice roll", "Steamed bun", "Flatbread"]),
    ("What is the main ingredient in a traditional pumpkin pie?", "Pumpkin puree", ["Butternut squash", "Sweet potato", "Acorn squash"]),
    ("What is the name of the Belgian waffle with deep pockets and light batter?", "Brussels waffle", ["Liège waffle", "American waffle", "Gaufre"]),
    ("What is the name of the British afternoon meal of sandwiches, scones, and cakes?", "Afternoon tea", ["High tea", "Cream tea", "Elevenses"]),
    ("What is the name of the Greek dish of layers of eggplant, meat, and béchamel?", "Moussaka", ["Pastitsio", "Spanakopita", "Dolmades"]),
    ("What colour is raw beef?", "Red", ["Pink", "Brown", "Grey"]),
    ("What is the process of browning the surface of food called?", "Searing", ["Blanching", "Poaching", "Braising"]),
    ("What type of dough is used to make cinnamon rolls?", "Enriched yeast dough", ["Puff pastry", "Choux pastry", "Shortcrust pastry"]),
    ("What is the name of the alcoholic drink made from blue agave?", "Tequila", ["Mezcal", "Pulque", "Raicilla"]),
    ("What seed is used to make sesame oil?", "Sesame seeds", ["Sunflower seeds", "Poppy seeds", "Flax seeds"]),
    ("What is the name of the traditional Indian lentil dish?", "Dal", ["Biryani", "Korma", "Tikka"]),
    ("What type of fish is used in traditional Scottish smoked haddock kedgeree?", "Haddock", ["Cod", "Salmon", "Mackerel"]),
    ("What is the name of the Italian bread dip made with olive oil and herbs?", "Bruschetta", ["Crostini", "Focaccia", "Panzanella"]),
    ("What is the name of the sugary glaze applied to doughnuts?", "Icing", ["Fondant", "Ganache", "Royal icing"]),
    ("What vegetable is the main ingredient in a traditional borscht soup?", "Beetroot", ["Cabbage", "Tomatoes", "Carrots"]),
    ("What is the name of the Japanese pickled ginger served with sushi?", "Gari", ["Shoyu", "Wasabi", "Ponzu"]),
    ("What herb is used to make a traditional Italian pesto sauce?", "Basil", ["Parsley", "Oregano", "Thyme"]),
    ("What is the name of the bread stuffed with meat and vegetables in Lebanon?", "Shawarma wrap", ["Kibbeh", "Fattoush", "Manakeesh"]),
    ("What is the traditional sauce served with turkey at Thanksgiving?", "Gravy", ["Cranberry sauce", "Stuffing", "Hollandaise"]),
    ("What is the name of the Middle Eastern sesame candy?", "Halva", ["Baklava", "Kunafeh", "Loukoum"]),
    ("What country is known for creating the Wiener Schnitzel?", "Austria", ["Germany", "Switzerland", "Hungary"]),
    ("What is the name of the Italian bread with olive oil and rosemary?", "Focaccia", ["Ciabatta", "Grissini", "Piadina"]),
    ("What is the main ingredient in a traditional macaroni and cheese?", "Pasta and cheese sauce", ["Pasta and tomato sauce", "Rice and cheese", "Potatoes and cheese"]),
    ("What is the name of the Swiss melted cheese dish eaten with bread?", "Fondue", ["Raclette", "Rösti", "Zürcher Geschnetzeltes"]),
    ("What is the name of the traditional English roast eaten on Sundays?", "Sunday roast", ["Yorkshire pudding", "Toad in the hole", "Shepherd's pie"]),
    ("What type of sugar is used to make brown sugar?", "White sugar with molasses", ["Raw cane sugar", "Coconut sugar", "Turbinado"]),
    ("What is the name of the sweet Japanese rolled omelette?", "Tamagoyaki", ["Dashimaki", "Gyotanuki", "Ikura"]),
    ("What is the name of the orange-coloured sauce made from cheddar and cream used in nachos?", "Nacho cheese sauce", ["Queso fundido", "Mornay sauce", "Béchamel"]),
    ("What cooking instrument is used to measure the internal temperature of meat?", "Meat thermometer", ["Probe thermometer", "Infrared gun", "Digital scale"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What is the chemical compound responsible for the heat in chili peppers?", "Capsaicin", ["Piperine", "Sinigrin", "Allicin"]),
    ("What is the process of cooking food in a sealed bag submerged in water at a precise temperature called?", "Sous vide", ["Confit", "Poaching", "Braising"]),
    ("What Italian region is Prosciutto di Parma from?", "Emilia-Romagna", ["Tuscany", "Lombardy", "Veneto"]),
    ("What is the name of the Japanese knife-making tradition used in kitchen knives?", "Honyaki", ["Kasumi", "Warikomi", "Sanmai"]),
    ("What is the Maillard reaction?", "A chemical reaction between amino acids and sugars that causes browning", ["The process of fat breaking down during cooking", "The way proteins coagulate when heated", "The method of caramelizing sugars"]),
    ("What type of tea is used in a traditional British chai?", "Assam", ["Darjeeling", "Ceylon", "Nilgiri"]),
    ("What is the difference between stock and broth?", "Stock is made from bones, broth from meat", ["Broth is thicker than stock", "They are identical", "Stock is always salted, broth is not"]),
    ("What is the name of the French term for a mixture of equal parts flour and butter used to thicken sauces?", "Roux", ["Velouté", "Beurre manié", "Liaison"]),
    ("What is the name of the traditional Moroccan slow-cooked stew made in a conical clay pot?", "Tagine", ["Couscous", "Harira", "Bastilla"]),
    ("What is the difference between jam, jelly, and preserves?", "Preserves contain whole fruit pieces, jam is crushed, jelly is clear", ["They are all the same", "Jam uses less sugar than jelly", "Preserves are always cooked longer"]),
    ("What is the name of the Japanese method of selecting and rating sushi chefs?", "Shokunin", ["Itamae", "Kanpai", "Omakase"]),
    ("What is the chemical process that turns grape juice into wine?", "Fermentation", ["Distillation", "Pasteurisation", "Maceration"]),
    ("What is the name of the traditional bread used in Ethiopian cuisine eaten with stews?", "Injera", ["Teff bread", "Kitcha", "Ambasha"]),
    ("What is the name of the Italian cured ham that is aged for at least 12 months?", "Prosciutto crudo", ["Coppa", "Mortadella", "Bresaola"]),
    ("What is the name of the Mexican cooking technique using roasted chiles as a sauce base?", "Mole", ["Adobo", "Salsa roja", "Enchilada sauce"]),
    ("What does 'umami' literally mean in Japanese?", "Pleasant savory taste", ["Bitter aftertaste", "Fifth flavor", "Deep sweetness"]),
    ("What is the name of the Peruvian raw fish dish marinated in citrus juice?", "Ceviche", ["Tiradito", "Leche de tigre", "Anticuchos"]),
    ("What is the name of the French cooking technique for searing meat then finishing in an oven?", "Sauté-roast", ["En papillote", "Poêler", "Braising"]),
    ("What is the name of the Indian bread made from unleavened dough cooked on a griddle?", "Chapati", ["Naan", "Puri", "Bhatura"]),
    ("What is the fermented fish sauce used extensively in Southeast Asian cooking?", "Fish sauce (nam pla)", ["Oyster sauce", "Hoisin sauce", "Soy sauce"]),
    ("What is the name of the Portuguese custard tart with a flaky crust?", "Pastéis de nata", ["Arroz doce", "Bola de Berlim", "Queijada"]),
    ("What type of cheese is Roquefort?", "Blue cheese from sheep's milk", ["Soft white cheese", "Hard aged cheese", "Semi-soft washed rind"]),
    ("What is the name of the traditional Irish stew made with lamb?", "Irish stew", ["Colcannon", "Coddle", "Boxty"]),
    ("What is the name of the oil pressed from olives at the first cold press?", "Extra virgin olive oil", ["Pure olive oil", "Light olive oil", "Virgin olive oil"]),
    ("What is the name of the Chinese technique of quick high-heat cooking in a wok?", "Stir-frying", ["Wok-smoking", "Flash-frying", "Bao cooking"]),
    ("What ingredient is used to make bread rise in commercial baking?", "Commercial yeast (Saccharomyces cerevisiae)", ["Baking powder", "Wild yeast only", "Cream of tartar"]),
    ("What is the name of the French pastry made from choux dough shaped into a ring?", "Paris-Brest", ["Éclair", "Profiterole", "Croquembouche"]),
    ("What is the name of the traditional Jamaican jerk seasoning's most important ingredient?", "Scotch bonnet pepper", ["Allspice", "Thyme", "Cinnamon"]),
    ("What is the name of the slow-cooked pork dish from Southern United States?", "Pulled pork", ["Carnitas", "Brisket", "Ribs"]),
    ("What is the name of the Japanese technique of grilling over charcoal?", "Yakitori", ["Robatayaki", "Teppanyaki", "Yakiniku"]),
    ("What is the name of the sugar work technique of pulling hot sugar into hair-like strands?", "Spun sugar", ["Nougatine", "Pastillage", "Isomalt"]),
    ("What is the name of the aged balsamic vinegar that must come from Modena or Reggio Emilia?", "Aceto Balsamico Tradizionale", ["Crema di balsamico", "Balsamic glaze", "Wine vinegar"]),
    ("What is the name of the dish of potatoes cooked with cream and garlic?", "Gratin dauphinois", ["Lyonnaise potatoes", "Pommes boulangère", "Vichyssoise"]),
    ("What is the cooking term for cooking vegetables briefly in boiling water then cooling in ice water?", "Blanching", ["Parboiling", "Steaming", "Poaching"]),
    ("What country produces Manchego cheese?", "Spain", ["Mexico", "Portugal", "Argentina"]),
    ("What is the name of the paste made from ground almonds used in confectionery?", "Marzipan", ["Frangipane", "Almond paste", "Praline"]),
    ("What is the name of the aromatic Indian spice blend used in curries?", "Garam masala", ["Curry powder", "Masala chai", "Chaat masala"]),
    ("What is the name of the French culinary technique of cooking in a water bath?", "Bain-marie", ["Sous vide", "Double boiler", "Steaming"]),
    ("What is the name of the classic French soup of leeks, potatoes, and cream?", "Vichyssoise", ["Potage parmentier", "Velouté", "Soupe bonne femme"]),
    ("What is the name of the Japanese method of pickling vegetables in rice bran?", "Nukazuke", ["Tsukemono", "Shiozuke", "Asazuke"]),
    ("What is the name of the thin, unleavened flatbread used in Jewish Passover?", "Matzo", ["Challah", "Lavash", "Pita"]),
    ("What is the name of the Lebanese dish of raw meat (usually lamb) mixed with bulgur?", "Kibbeh nayyeh", ["Kofta", "Kafta", "Arayes"]),
    ("What is the name of the fermented black soybean used in Chinese cooking?", "Douchi", ["Doubanjiang", "Tianmianjiang", "Hoisin"]),
    ("What is the traditional method of preserving food in salt or brine called?", "Curing", ["Brining", "Pickling", "Smoking"]),
    ("What is the difference between gelatine and agar?", "Agar is plant-based, gelatine is animal-based", ["They are identical", "Agar is stronger", "Gelatine is plant-based"]),
    ("What is the name of the cooking fat rendered from pig back fat?", "Lard", ["Suet", "Schmaltz", "Dripping"]),
    ("What is the name of the classic cocktail sauce served with oysters in France?", "Mignonette", ["Béarnaise", "Gribiche", "Rémoulade"]),
    ("What is the name of the Georgian walnut sauce used in Eastern European cooking?", "Satsivi", ["Tkemali", "Ajika", "Bazhe"]),
    ("What is the name of the Japanese soup stock made from kombu and bonito flakes?", "Dashi", ["Tsuyu", "Ponzu", "Mirin"]),
    ("What is the name of the thick, sweet Japanese soy sauce?", "Teriyaki sauce", ["Tamari", "Tonkatsu sauce", "Yakitori sauce"]),
    ("What is the name of the Indian spiced tea made with milk?", "Masala chai", ["Kashmiri chai", "Irani chai", "Tandoori chai"]),
    ("What is the name of the traditional Catalan dish of grilled vegetables with romesco sauce?", "Escalivada", ["Samfaina", "Pa amb tomàquet", "Fideuà"]),
    ("What is the name of the Southern United States breakfast dish of cornmeal porridge?", "Grits", ["Polenta", "Cornmush", "Farina"]),
    ("What is the name of the German sour cream used as a condiment?", "Schmand", ["Quark", "Crème fraîche", "Sauerrahm"]),
    ("What is the culinary term for briefly frying herbs or spices in fat before adding other ingredients?", "Blooming", ["Tempering", "Sweating", "Toasting"]),
    ("What is the name of the Hungarian braised meat dish seasoned with paprika?", "Goulash", ["Pörkölt", "Paprikash", "Lecsó"]),
    ("What is the name of the crystallized sugar coating on confectionery?", "Dragée", ["Praline", "Fondant", "Marzipan"]),
    ("What is the name of the traditional Provençal fish stew from Marseille?", "Bouillabaisse", ["Bourride", "Soupe de poisson", "Chaudrée"]),
    ("What is the name of the Dutch technique of slow-cooking meat in its own fat?", "Confit", ["Braise", "Stew", "En papillote"]),
    ("What is the name of the Vietnamese dipping sauce made with fish sauce, lime, and chili?", "Nước chấm", ["Hoisin sauce", "Sriracha", "Prik nam pla"]),
    ("What is the name of the thick yogurt strained to remove liquid?", "Greek yogurt", ["Labneh", "Skyr", "Quark"]),
    ("What is the name of the Chinese steamed bun filled with meat or vegetables?", "Baozi", ["Mantou", "Xiaolongbao", "Jianbing"]),
    ("What is the process of slowly cooking a tough cut of meat in liquid in a covered pot?", "Braising", ["Stewing", "Poaching", "Simmering"]),
    ("What is the name of the Mexican sauce made from tomatillos?", "Salsa verde", ["Mole verde", "Crema", "Pico de gallo"]),
    ("What is the name of the traditional British pudding cooked in a cloth?", "Spotted dick", ["Treacle pudding", "Jam roly-poly", "Bread and butter pudding"]),
    ("What is the Japanese term for the seventh umami taste?", "Kokumi", ["Shibumi", "Karai", "Nigami"]),
    ("What is the name of the Italian cold cuts served as an appetizer?", "Antipasto", ["Affettati", "Salumi", "Cicchetti"]),
    ("What is the name of the French technique of cooking fish en papillote?", "En papillote", ["Poaching", "Steaming", "Baking"]),
    ("What is the name of the vinegar-based sauce served with fish and chips in the UK?", "Malt vinegar", ["White wine vinegar", "Apple cider vinegar", "Red wine vinegar"]),
    ("What is the name of the Filipino slow-cooked pork dish in soy sauce and vinegar?", "Adobo", ["Kare-kare", "Sinigang", "Lechon"]),
    ("What is the name of the Colombian hot chocolate made with cheese?", "Chocolate santafereño", ["Canelazo", "Champús", "Masato"]),
    ("What is the name of the Indian technique of tempering spices in hot oil?", "Tadka", ["Bhuna", "Dum", "Dhungar"]),
    ("What is the name of the French sauce made from stock reduced with red wine and bone marrow?", "Bordelaise", ["Chasseur", "Périgourdine", "Marchand de vin"]),
    ("What is the name of the Italian sandwich made with braised veal and gremolata in Milan?", "Osso buco with risotto", ["Panino con cotoletta", "Tramezzino", "Rosetta"]),
    ("What is the name of the Sichuan ingredient that causes a numbing sensation?", "Sichuan peppercorn", ["Star anise", "Szechuan chili", "White pepper"]),
    ("What is the name of the Turkish cold yogurt soup?", "Cacık", ["Tarator", "Tzatziki", "Jajouki"]),
    ("What is the name of the Japanese technique of fermenting fish in rice?", "Narezushi", ["Funazushi", "Oshizushi", "Temakizushi"]),
    ("What is the name of the Portuguese piri-piri sauce's main ingredient?", "African bird's eye chili", ["Habanero", "Serrano", "Cayenne"]),
    ("What is the name of the Russian salad made with beets and herring?", "Dressed Herring (Shuba)", ["Olivier salad", "Vinegret", "Mimosa salad"]),
    ("What is the name of the traditional New Orleans brunch drink of brandy and milk?", "Brandy Milk Punch", ["Sazerac", "Ramos Gin Fizz", "Hurricane"]),
    ("What is the name of the Swedish fermented herring that is famously odorous?", "Surströmming", ["Gravlax", "Janssons frestelse", "Lutfisk"]),
    ("What is the name of the Chinese method of roasting meat with soy sauce and honey?", "Char siu", ["Peking duck", "Red cooking", "Crispy pork belly"]),
    ("What is the cooking term for the process of cooking meat over indirect heat for a long time?", "Smoking", ["Grilling", "Barbecuing", "Roasting"]),
    ("What is the name of the Polish dumpling similar to a pierogi filled with meat?", "Uszka", ["Kopytka", "Kluski śląskie", "Pyzy"]),
    ("What is the name of the classic French butter sauce made from shallots, vinegar, and tarragon?", "Béarnaise", ["Beurre blanc", "Hollandaise", "Choron"]),
    ("What is the name of the Catalan custard dessert with a caramelized sugar top?", "Crema catalana", ["Flan", "Panna cotta", "Crème brûlée"]),
    ("What is the name of the French pastry cream used in mille-feuille and éclairs?", "Crème pâtissière", ["Crème Chantilly", "Crème anglaise", "Crème mousseline"]),
    ("What is the name of the Italian bread made with lard and pork rind?", "Gnocco fritto", ["Tigelle", "Piadina", "Crescia"]),
    ("What is the name of the method of preserving food in sugar?", "Crystallization or candying", ["Conserving", "Potting", "Confiting"]),
    ("What is the name of the Nigerian stew made with egusi (melon seeds)?", "Egusi soup", ["Jollof rice", "Pepper soup", "Ogbono soup"]),
    ("What is the name of the flaky French pastry tube filled with cream?", "Cannoli", ["Mille-feuille", "Sfogliatelle", "Paris-Brest"]),
    ("What is the name of the Greek slow-cooked lamb dish often cooked underground?", "Kleftiko", ["Souvlaki", "Gyros", "Moussaka"]),
    ("What is the Japanese term for the thin slices of raw meat or fish arranged beautifully?", "Carpaccio", ["Tataki", "Sashimi", "Aburi"]),
    ("What is the name of the New Mexico green sauce made with roasted green chiles?", "Green chile sauce", ["Salsa verde", "Chimichurri", "Mole verde"]),
    ("What is the name of the Indian clarified butter widely used in cooking?", "Ghee", ["Vanaspati", "Dalda", "Coconut oil"]),
    ("What is the name of the traditional feast in Hawaii cooked underground?", "Kalua pig / Imu", ["Luau", "Poi feast", "Poke celebration"]),
    ("What is the name of the Vietnamese cold rolls made with rice paper, shrimp, and herbs?", "Gỏi cuốn", ["Chả giò", "Bánh cuốn", "Bánh tráng nướng"]),
    ("What is the name of the thick sweet syrup made by reducing pomegranate juice?", "Pomegranate molasses", ["Grenadine", "Tamarind paste", "Date syrup"]),
    ("What is the name of the Spanish smoked paprika made from dried peppers?", "Pimentón de la Vera", ["Paprika dulce", "Ñora paste", "Ancho powder"]),
    ("What is the name of the traditional Austrian dessert pastry known for its paper-thin dough?", "Strudelteig", ["Filo pastry", "Puff pastry", "Flaky pastry"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is the name of the chemical reaction where ethanol is converted into acetic acid in wine-making?", "Acetic acid fermentation", ["Malolactic fermentation", "Alcoholic fermentation", "Acetaldehyde reaction"]),
    ("What is the name of the Japanese technique of aging fish by wrapping it in kelp?", "Kobu-jime", ["Shio-koji", "Nuka-zuke", "Ichiyaboshi"]),
    ("What is the name of the French sauce made from crayfish shells and cream?", "Sauce Nantua", ["Bisque", "Américaine", "Cardinal"]),
    ("What is the name of the Basque cake from the Pyrenees-Atlantiques region?", "Gâteau basque", ["Tarte flambée", "Tourtière", "Gateau Breton"]),
    ("What cooking technique is described by the French term 'monter au beurre'?", "Whisking cold butter into a sauce off the heat to enrich it", ["Clarifying butter", "Making beurre blanc", "Emulsifying with butter"]),
    ("What is the Scoville scale used to measure?", "The heat (pungency) of chili peppers", ["The acidity of vinegar", "The fermentation level of cheese", "The sugar content of fruit"]),
    ("What is the name of the traditional Trinidadian meat pie with a filling of spiced meat?", "Pastelle", ["Aloo pie", "Doubles", "Phulouri"]),
    ("What is the name of the rare and expensive Japanese beef from Kagoshima?", "Kagoshima Wagyu A5", ["Kobe beef", "Matsusaka beef", "Ōmi beef"]),
    ("What is the name of the classical French sauce made from veal stock, cream, and mushrooms?", "Sauce Suprême", ["Sauce Allemande", "Sauce Ivoire", "Velouté"]),
    ("What is the name of the crystalline sugar that forms on the surface of chocolate during temperature changes?", "Bloom", ["Tempering", "Condensation", "Crystallization"]),
    ("What is the name of the traditional Slovenian honey cake with a wafer base?", "Medeni kolač", ["Potica", "Prekmurska gibanica", "Kremšnita"]),
    ("What is the French culinary term for cutting food into small, even cubes?", "Brunoise", ["Julienne", "Chiffonade", "Jardinière"]),
    ("What is the name of the method of aging beef in a controlled environment to tenderize it?", "Dry-aging", ["Wet-aging", "Marinating", "Brining"]),
    ("What chemical compound makes wasabi hot?", "Allyl isothiocyanate", ["Capsaicin", "Piperine", "Sinigrin"]),
    ("What is the name of the Piedmontese dish of braised beef in Barolo wine?", "Brasato al Barolo", ["Bollito misto", "Tajarin al ragù", "Finanziera"]),
    ("What is the name of the Lebanese flatbread with za'atar and olive oil?", "Manakeesh", ["Marquq", "Khubz", "Arayes"]),
    ("What is the name of the Portuguese fermented cornmeal bread from the Azores?", "Pão sovado", ["Broa", "Pão de milho", "Carcaça"]),
    ("What is the name of the chemical that causes onions to make your eyes water?", "Syn-propanethial-S-oxide", ["Allicin", "Capsaicin", "Sinigrin"]),
    ("What is the name of the traditional Belgian beer style with wild yeast fermentation?", "Lambic", ["Gueuze", "Kriek", "Faro"]),
    ("What is the name of the Hungarian term for a paprika-braised chicken dish?", "Chicken paprikash", ["Goulash", "Pörkölt", "Lecsó"]),
    ("What is the name of the Indian technique of tempering mustard seeds in oil?", "Tadka/Chaunk", ["Bhuna", "Dum", "Tarka daal technique"]),
    ("What is the traditional preparation of 'fondue bourguignonne'?", "Pieces of beef cooked in hot oil at the table", ["Beef cooked in broth", "Cheese melted with white wine", "Chocolate for dessert"]),
    ("What is the name of the Albanian cornbread baked in a pan?", "Bukë misri", ["Flija", "Petulla", "Tarator"]),
    ("What is the name of the fermented Korean soybean paste different from miso?", "Doenjang", ["Ganjang", "Gochujang", "Cheonggukjang"]),
    ("What is the classic French technique for creating a clear broth called?", "Consommé clarification using a raft", ["Clarification", "Defatting", "Remouillage"]),
    ("What is the name of the Japanese technique of cutting fish so it fans into a 'book'?", "Tataki-giri", ["Sogigiri", "Kazarigiri", "Usutzukuri"]),
    ("What is the name of the Armenian string cheese flavoured with black cumin?", "Chechil", ["Chanakh", "Lori", "Motal"]),
    ("What is the technique used to emulsify butter into a sauce without it breaking?", "Monter au beurre at below 65°C", ["Roux thickening", "Liaison with cream", "Beurre blanc method"]),
    ("What is the name of the Ethiopian spiced clarified butter used in cooking?", "Niter kibbeh", ["Ghee", "Awaze", "Berbere"]),
    ("What is the name of the Venetian dish of dried salted cod rehydrated and whipped with olive oil?", "Baccalà mantecato", ["Brandade", "Stoccafisso", "Baccalà alla livornese"]),
    ("What is the name of the South African fermented corn porridge?", "Umqombothi", ["Uphuthu", "Pap", "Mieliepap"]),
    ("What is the name of the ancient Roman fish sauce used as a condiment?", "Garum", ["Liquamen", "Muria", "Allec"]),
    ("What is the French culinary technique called 'à la nage'?", "Cooking seafood in an aromatic court-bouillon and serving it in the liquid", ["Pan-frying in a nonstick pan", "Poaching in butter", "Braising in cream"]),
    ("What is the name of the Peruvian fermented corn beverage?", "Chicha de jora", ["Chica morada", "Pisco", "Maté de coca"]),
    ("What is the name of the Italian technique of cooking risotto using butter, cheese, and vigorous stirring?", "Mantecatura", ["Soffritto", "Tostatura", "Risottare"]),
    ("What is the name of the Yemenite Jewish meat stew cooked overnight?", "Hamine", ["Cholent", "Adafina", "Dafina"]),
    ("What is the name of the Oaxacan black mole made with over 30 ingredients?", "Mole negro", ["Mole coloradito", "Mole amarillo", "Mole rojo"]),
    ("What is the name of the classic French cake made with candied fruit soaked in rum?", "Savarin", ["Baba au rhum", "Kouglof", "Cramique"]),
    ("What is the name of the Japanese technique of lightly searing the outside of fish while leaving the interior raw?", "Aburi", ["Tataki", "Yaki", "Sumi-yaki"]),
    ("What is the name of the French sauce from Lyon made with shallots, butter, and bone marrow?", "Sauce Lyonnaise", ["Bordelaise", "Périgueux", "Marchand de vin"]),
    ("What is the name of the ancient Egyptian beer made from emmer wheat?", "Hqt (Heqet)", ["Bouza", "Zythos", "Kvass"]),
    ("What is the name of the Austrian flour dumpling that accompanies many meat dishes?", "Semmelknödel", ["Serviettenknödel", "Tiroler Knödel", "Leberknödel"]),
    ("What is the name of the traditional Breton pancake made from buckwheat flour?", "Galette de sarrasin", ["Crêpe bretonne", "Blini", "Farinata"]),
    ("What is the scientific name of the truffle species known as the 'white truffle of Périgord'?", "Tuber melanosporum", ["Tuber magnatum", "Tuber aestivum", "Tuber borchii"]),
    ("What is the name of the traditional Basque sauce made from dried peppers, garlic, and oil?", "Salsa vizcaína", ["Pil-pil", "Salsa verde", "Marmitako sauce"]),
    ("What is the name of the German technique of curing pork in brine then hot-smoking it?", "Schwarzwälder Schinken process", ["Speck curing", "Kassler process", "Westfälischer process"]),
    ("What is the name of the Taiwanese breakfast egg crepe with scallions?", "Dan bing", ["Jianbing", "Chung you bing", "Bao bing"]),
    ("What is the name of the Jewish chicken dish braised with tomatoes and sweet peppers?", "Shakshuka (Israeli variation)", ["Circassian chicken", "Chicken sofrito", "Chicken Marbella"]),
    ("What is the name of the Lebanese sauce made from garlic emulsified with lemon and oil?", "Toum", ["Aioli", "Skordalia", "Tzatziki"]),
    ("What is the name of the Georgian spiced walnut paste sauce?", "Bazhe", ["Satsivi", "Tkemali", "Adjika"]),
    ("What is the culinary term for the liquid produced by cooking meat or vegetables called when used as a sauce base?", "Fond (or pan drippings)", ["Jus", "Glace", "Demi-glace"]),
    ("What is the name of the Cantonese technique of poaching chicken whole in barely simmering water?", "White-cut chicken (Bak-Cit Gai)", ["Steamed chicken", "Soy sauce chicken", "Salt-baked chicken"]),
    ("What is the name of the traditional Swedish recipe for Christmas rice pudding with an almond?", "Risgrynsgröt / Ris à la Malta", ["Risalamande", "Riz au lait", "Arroz con leche"]),
    ("What is the name of the Uzbek rice dish cooked with lamb, carrots, and cumin?", "Plov", ["Pilaf", "Mansaf", "Kabsa"]),
    ("What is the name of the Italian pasta dough technique of kneading until smooth and elastic?", "Impasto", ["Sfogliare", "Stirare", "Riposare"]),
    ("What is the name of the Moroccan preserved lemon technique's key ingredient?", "Salt-preserved lemon rind", ["Citric acid", "Sugar and salt", "Vinegar"]),
    ("What is the name of the French confection of meringue discs sandwiched with cream or buttercream?", "Vacherin", ["Pavlova", "Dacquoise", "Japonaise"]),
    ("What is the name of the Japanese fermented soybean that produces stringy threads when stirred?", "Natto", ["Miso", "Tempeh", "Douchi"]),
    ("What is the name of the Sicilian layered sponge cake filled with ricotta and marzipan?", "Cassata", ["Cannolo", "Genovese", "Sfincione"]),
    ("What is the name of the historical cooking technique of cooking in sealed pots buried in embers?", "Haybox cooking / Firehole cooking", ["Confit", "En papillote", "Sous vide"]),
    ("What is the name of the Colombian street food of corn cakes stuffed with cheese?", "Arepa", ["Empanada", "Cachapa", "Tortilla"]),
    ("What is the French culinary term for peeling, deseeding, and cutting tomatoes?", "Concasser", ["Tourner", "Mirepoix", "Macedoine"]),
    ("What is the name of the Scandinavian dessert of cloudberries and whipped cream?", "Multekrem", ["Rødgrød", "Tilslørte bondepiker", "Fromage"]),
    ("What is the name of the traditional Yucatecan dish of pork marinated in achiote cooked underground?", "Cochinita pibil", ["Al pastor", "Carnitas", "Barbacoa"]),
    ("What is the name of the Korean technique of slow-cooking beef short ribs?", "Galbijjim", ["Galbi-gui", "Bulgogi", "Doenjang-jjigae"]),
    ("What is the name of the French term for a mixture of diced vegetables of uniform size?", "Brunoise", ["Julienne", "Mirepoix", "Salpicon"]),
    ("What is the name of the Cuban sandwich made with ham, pork, cheese, pickles, and mustard?", "Cubano", ["Medianoche", "Elena Ruz", "Mixto"]),
    ("What is the name of the central Asian dairy product made from fermented mare's milk?", "Kumiss", ["Kefir", "Ayran", "Tan"]),
    ("What is the name of the very thin Italian pasta from Bologna used in lasagne?", "Sfoglia bolognese", ["Lasagne verdi", "Pasta all'uovo", "Sfoglia tirata"]),
    ("What is the name of the Iranian sweet rice dish with orange peel and saffron?", "Shirin polo", ["Zereshk polo", "Tahdig", "Baghali polo"]),
    ("What is the name of the Basque fisherman's tuna and potato stew?", "Marmitako", ["Ttoro", "Zurrukutuna", "Bacalao pil-pil"]),
    ("What is the name of the classical sauce of mayonnaise with capers and cornichons?", "Sauce gribiche", ["Rémoulade", "Sauce Tartare", "Ravigote"]),
    ("What is the name of the Ethiopian bread baked in a clay pot for special occasions?", "Ambasha", ["Injera", "Kitcha", "Dabo"]),
    ("What is the name of the Japanese technique of lightly coating food in potato starch before frying?", "Karaage", ["Tempura", "Katsu", "Agemono"]),
    ("What is the name of the Sri Lankan coconut milk rice dish wrapped in banana leaves?", "Kiribath", ["Hoppers", "String hoppers", "Pittu"]),
    ("What is the name of the Romanian polenta dish traditionally served with sour cream and cheese?", "Mămăligă", ["Tocăniță", "Ciorba", "Sarmale"]),
    ("What is the name of the French technique for glazing pastries with a jam diluted with water?", "Nappage", ["Glacer", "Chablonner", "Dorure"]),
    ("What is the name of the Indonesian grilled meat dish served with peanut sauce?", "Satay", ["Rendang", "Gado-gado", "Pecel"]),
    ("What is the name of the Portuguese bread soup from Alentejo made with bread, garlic, and olive oil?", "Açorda", ["Caldo verde", "Sopa de pedra", "Migas"]),
    ("What is the name of the Maltese bread ring coated with sesame seeds?", "Ftira", ["Ħobż", "Pastizzi", "Qassatat"]),
    ("What is the name of the French pastry cream stabilised with gelatine?", "Bavarois", ["Crème diplomatique", "Chiboust cream", "Mousse"]),
    ("What is the name of the Swiss potato dish of grated then pan-fried potatoes?", "Rösti", ["Gratin", "Zürcher Geschnetzeltes", "Älplermagronen"]),
    ("What is the name of the classic Japanese fish cake made from surimi?", "Kamaboko", ["Chikuwa", "Hanpen", "Narutomaki"]),
    ("What is the name of the traditional Venetian rice dish served in its own broth?", "Riso al salto", ["Risotto in brodo", "Risi e bisi", "Risotto all'onda"]),
    ("What is the name of the ancient Egyptian bread made from emmer wheat found in tombs?", "Ta", ["Aish baladi", "Feteer", "Shamsi"]),
    ("What is the name of the Colombian specialty of slow-cooked tripe and chickpea stew?", "Mondongo", ["Sancocho", "Cazuela de mariscos", "Bandeja paisa"]),
    ("What is the name of the Finnish rye bread ring eaten particularly at Christmas?", "Ruisreikäleipä", ["Hapankorppu", "Näkkileipä", "Ruisleipä"]),
    ("What is the name of the technique used in molecular gastronomy to make spheres using sodium alginate?", "Spherification", ["Emulsification", "Gelification", "Encapsulation"]),
    ("What is the name of the classic American chop suey dish's country of origin?", "United States (Chinese-American)", ["China", "Malaysia", "Philippines"]),
    ("What is the name of the classic Vienna pastry of thin apple-filled rolled dough?", "Apfelstrudel", ["Millirahmstrudel", "Quarkstrudel", "Topfenstrudel"]),
    ("What is the name of the West African technique of smoking fish over smoldering wood?", "Cold smoking (Banda)", ["Hot smoking", "Klui-klui process", "Suya technique"]),
    ("What is the name of the Spanish cold sweet made from tiger nuts soaked and blended with water?", "Horchata de chufa", ["Leche de tigre", "Agua de Valencia", "Granizado"]),
    ("What is the name of the Tunisian spice paste made from dried chilies, garlic, and caraway?", "Harissa", ["Chermoula", "Ras el hanout", "Baharat"]),
    ("What is the name of the classic French bread-based stuffing for poultry?", "Farce", ["Duxelles", "Liaison", "Mirepoix"]),
    ("What is the name of the traditional Welsh cake cooked on a bakestone?", "Welsh cake (Pice ar y maen)", ["Bara brith", "Teisen lap", "Crempog"]),
    ("What is the name of the traditional Laotian fermented fish paste?", "Padaek", ["Prahok", "Trassi", "Belacan"]),
    ("What is the name of the Japanese technique of aging and fermenting fish in salt?", "Shiokara", ["Narezushi", "Funa-zushi", "Oshizushi"]),
    ("What is the name of the Norwegian fermented trout buried in the ground?", "Rakfisk", ["Lutefisk", "Gravlax", "Surströmming"]),
    ("What is the name of the Maltese slow-cooked rabbit stew?", "Stuffat tal-fenek", ["Bragioli", "Lampuki pie", "Ross fil-forn"]),
    ("What is the name of the classic French black truffle sauce served with pâté en croûte?", "Sauce Périgueux", ["Bordelaise", "Madère", "Chasseur"]),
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
                "hint": f"{level.capitalize()} food question - think carefully.",
                "active": True,
                "createdBy": "seed_food_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed food trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing food Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} food questions.")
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
        print(f"Wiped {deleted} existing food questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} food questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
