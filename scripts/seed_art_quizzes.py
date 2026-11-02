#!/usr/bin/env python3
"""Seed 300 ART trivia questions into Firestore."""

from __future__ import annotations
import argparse, random, re
from typing import List, Tuple
import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "art"
CATEGORY_NAME = "Art"
SHUFFLE_SEED = 20250115

EASY: List[Tuple[str, str, List[str]]] = [
    ("Who painted the Mona Lisa?", "Leonardo da Vinci", ["Michelangelo", "Raphael", "Sandro Botticelli"]),
    ("Who painted the Sistine Chapel ceiling?", "Michelangelo", ["Leonardo da Vinci", "Raphael", "Caravaggio"]),
    ("Who painted The Starry Night?", "Vincent van Gogh", ["Paul Gauguin", "Claude Monet", "Paul Cézanne"]),
    ("Who painted The Scream?", "Edvard Munch", ["Gustav Klimt", "Egon Schiele", "Ernst Ludwig Kirchner"]),
    ("Who painted The Persistence of Memory (melting clocks)?", "Salvador Dalí", ["René Magritte", "Max Ernst", "Joan Miró"]),
    ("Who painted Girl with a Pearl Earring?", "Johannes Vermeer", ["Rembrandt van Rijn", "Frans Hals", "Jan Steen"]),
    ("Who sculpted The Thinker?", "Auguste Rodin", ["Michelangelo", "Donatello", "Lorenzo Ghiberti"]),
    ("What art movement is most associated with Pablo Picasso?", "Cubism", ["Surrealism", "Impressionism", "Expressionism"]),
    ("What is the Louvre?", "A famous art museum in Paris, France", ["The main art gallery in London", "A museum in Rome", "An art school in Florence"]),
    ("What is Impressionism?", "A 19th-century movement capturing fleeting moments with loose, visible brushwork", ["An art style using geometric shapes", "A movement rejecting all colour", "A style imitating ancient art"]),
    ("Who is the most famous Impressionist painter?", "Claude Monet", ["Édouard Manet", "Pierre-Auguste Renoir", "Camille Pissarro"]),
    ("What is Claude Monet most famous for painting?", "Water Lilies and light-filled landscapes", ["Large-scale murals", "Religious ceiling paintings", "Geometric abstractions"]),
    ("What is a 'portrait' in art?", "A painting or artwork depicting a person", ["A scene of the natural landscape", "A depiction of inanimate objects", "A large-scale religious painting"]),
    ("What is a 'still life' in art?", "An artwork depicting inanimate objects, often food or flowers", ["A painting of a calm landscape", "A sculpture of a sleeping figure", "A drawing of a static building"]),
    ("What is 'abstract art'?", "Art that does not attempt to represent reality accurately, using shapes, colours, and forms", ["Art depicting historical events", "Art made entirely from found objects", "Art that copies ancient styles"]),
    ("What was the Renaissance?", "A cultural and artistic revival in Europe roughly from the 14th to 17th centuries", ["A period of Gothic architecture in the 12th century", "A movement rejecting classical art", "A religious reformation in the 16th century"]),
    ("What is a 'fresco'?", "A painting technique executed on fresh wet plaster", ["A painting on silk fabric", "A type of watercolour on paper", "A print made by etching metal"]),
    ("What is the full name of the Mona Lisa?", "La Gioconda (Portrait of Lisa Gherardini)", ["La Bella Donna", "La Contessa", "La Principessa"]),
    ("Where is the Mona Lisa displayed?", "The Louvre Museum, Paris", ["The Uffizi Gallery, Florence", "The Vatican Museums, Rome", "The National Gallery, London"]),
    ("What did Sandro Botticelli paint?", "The Birth of Venus", ["The Annunciation", "The School of Athens", "The Last Supper"]),
    ("Where is the Sistine Chapel located?", "Vatican City, Rome", ["Florence, Italy", "Paris, France", "Madrid, Spain"]),
    ("What is 'oil painting'?", "A technique using pigments mixed with drying oils as a binder", ["A technique using water as the paint medium", "A technique applying hot wax with colour", "A technique printing colour onto paper"]),
    ("What is 'surrealism'?", "An art movement exploring the irrational world of dreams and the unconscious mind", ["An art style using only geometric shapes", "A movement depicting industrial society", "An art style based on mathematics"]),
    ("What is 'pop art'?", "An art movement incorporating imagery from popular culture and mass media", ["Abstract art created by dripping paint", "A movement celebrating folk art traditions", "A style depicting only natural landscapes"]),
    ("Who was Andy Warhol?", "An American pop artist famous for Campbell's Soup Cans and Marilyn Monroe screen prints", ["A British abstract painter", "A German Expressionist", "A French Impressionist"]),
    ("What does Leonardo da Vinci's 'Last Supper' depict?", "Jesus's final meal with the twelve apostles", ["The crucifixion of Jesus", "The birth of Jesus", "The resurrection of Jesus"]),
    ("Where is the 'Last Supper' displayed?", "Santa Maria delle Grazie, Milan", ["The Uffizi Gallery, Florence", "The Louvre, Paris", "St. Peter's Basilica, Rome"]),
    ("What is 'collage'?", "An art technique combining different materials — photos, paper, fabric — on a surface", ["A type of mosaic using glass tiles", "A technique of layering oil paint thickly", "A method of carving images into stone"]),
    ("What is 'perspective' in art?", "A technique for creating the illusion of depth on a flat surface", ["Using only primary colours in a painting", "The artist's personal viewpoint on a subject", "A style depicting objects without shadows"]),
    ("What is a 'self-portrait'?", "A painting or photograph the artist makes of themselves", ["A portrait commissioned by a patron", "A painting showing an artist at work", "A portrait of a family member"]),
    ("Who painted American Gothic (two figures by a house)?", "Grant Wood", ["Edward Hopper", "Andrew Wyeth", "Winslow Homer"]),
    ("Who was Rembrandt?", "A 17th-century Dutch master painter renowned for portraits and dramatic use of light", ["A 15th-century Italian Renaissance sculptor", "A 19th-century French Impressionist", "An 18th-century British landscape painter"]),
    ("What is the Uffizi Gallery?", "A famous art museum in Florence, Italy", ["A museum in Venice", "An art school in Rome", "A museum in Milan"]),
    ("What is the Guggenheim Museum?", "A modern art museum with renowned buildings in New York and Bilbao", ["The main national art museum of Germany", "A science museum in Washington D.C.", "A contemporary art space in Paris"]),
    ("Who was Frida Kahlo?", "A Mexican artist known for powerful self-portraits and surreal imagery", ["A Brazilian abstract painter", "A Cuban sculptor", "A Colombian photographer"]),
    ("What nationality was Pablo Picasso?", "Spanish", ["French", "Italian", "Portuguese"]),
    ("Who painted Water Lilies?", "Claude Monet", ["Camille Pissarro", "Alfred Sisley", "Berthe Morisot"]),
    ("What is 'sculpture'?", "Three-dimensional art created by shaping, carving, or assembling materials", ["A two-dimensional painted work on canvas", "A printed reproduction of a painting", "A drawing made on a large scale"]),
    ("What is 'pointillism'?", "A painting technique using small dots of pure colour that blend visually when seen from a distance", ["Large, sweeping brushstrokes applied quickly", "Thick layers of paint creating texture", "Using only two contrasting colours"]),
    ("Who developed pointillism?", "Georges Seurat", ["Paul Signac", "Vincent van Gogh", "Paul Gauguin"]),
    ("What is 'calligraphy'?", "The art of beautiful, stylised handwriting", ["A printmaking technique", "A type of textile art", "A paper-folding art"]),
    ("What is 'ceramics'?", "Art and objects made from clay fired in a kiln", ["Objects woven from fibres", "Art made from melted glass", "Objects cast from molten metal"]),
    ("What painting by Raphael depicts ancient Greek philosophers in discussion?", "The School of Athens", ["The Marriage of the Virgin", "The Transfiguration", "The Disputation of the Holy Sacrament"]),
    ("What is 'Baroque art'?", "A highly ornate and dramatic artistic style of the 17th century characterised by grandeur and emotion", ["A simple, geometric art style of the 20th century", "A minimal art movement using only black and white", "A medieval religious art style"]),
    ("What material is Michelangelo's statue of David made from?", "Marble", ["Bronze", "Limestone", "Terracotta"]),
    ("Who sculpted the statue of David (1501-04)?", "Michelangelo", ["Donatello", "Gian Lorenzo Bernini", "Lorenzo Ghiberti"]),
    ("Where is Michelangelo's statue of David displayed?", "Galleria dell'Accademia, Florence", ["The Vatican Museums", "The Uffizi Gallery", "The Louvre, Paris"]),
    ("What is 'origami'?", "The Japanese art of paper folding", ["A Japanese ink drawing technique", "A Chinese kite-making art", "A Korean textile weaving art"]),
    ("What is 'graffiti art'?", "Imagery or text created on walls or surfaces in public spaces", ["A type of museum installation", "Art created from recycled materials", "Art using spray paint on canvas in studios"]),
    ("Who is Banksy?", "A pseudonymous British street artist known for satirical and politically charged works", ["A famous American graffiti writer", "A Japanese street photographer", "A French performance artist"]),
    ("What is 'chiaroscuro'?", "An art technique using strong contrasts between light and dark areas", ["A technique using only flat, bright colours", "A method of printing in multiple colours", "A carving technique for stone relief"]),
    ("What is the 'Vitruvian Man'?", "A famous drawing by Leonardo da Vinci exploring ideal human body proportions", ["A Roman mosaic depicting a soldier", "A sculpture by Michelangelo", "A painting by Raphael"]),
    ("What is 'cubism' in art?", "A style where subjects are broken into geometric shapes and shown from multiple viewpoints simultaneously", ["A style painting only cubes and spheres", "A movement imitating architectural drawings", "An abstract movement using only curves"]),
    ("What is a 'triptych'?", "An artwork composed of three panels, often hinged together", ["A sculpture with three components", "A large single canvas painting", "A type of print made in three colours"]),
    ("What is 'impasto'?", "A thick, textured application of paint creating visible ridges and peaks on the surface", ["A smooth, flat application of paint", "A technique of diluting paint to transparency", "A stencilling technique"]),
    ("What is 'art nouveau'?", "An ornamental style from c.1890-1910 inspired by natural forms, flowing lines, and organic curves", ["A minimalist style of the 1960s", "A Cubist offshoot from 1905", "A geometric style from the 1930s"]),
    ("What is 'art deco'?", "A design style from the 1920s-30s using bold geometric shapes, symmetry, and rich materials", ["A 19th-century Romantic movement", "An art movement inspired by African masks", "A form of impressionism in architecture"]),
    ("What is 'expressionism'?", "An art movement prioritising the artist's emotional and subjective response over realistic depiction", ["A style precisely reproducing reality", "A movement using only calm, blue hues", "A printmaking movement in Germany"]),
    ("What is 'neo-classicism'?", "An 18th-19th century movement reviving the style and values of ancient Greece and Rome", ["A 20th-century movement mocking classical art", "A Baroque offshoot using darker colours", "A French movement rejecting all rules"]),
    ("What is a 'mosaic'?", "Art made by assembling small pieces of coloured glass, stone, or tile", ["Art made from paper cut-outs", "Art created by scratching into wax", "Art made from woven threads"]),
    ("What is the Tate Modern?", "A major modern and contemporary art gallery in London, housed in a former power station", ["The national portrait gallery of the UK", "A modern art museum in Edinburgh", "An art school in Manchester"]),
    ("What is the Metropolitan Museum of Art?", "One of the world's largest art museums, located in New York City", ["The national art museum of the USA in Washington D.C.", "A contemporary art museum in Los Angeles", "An ancient art museum in Boston"]),
    ("What is 'typography'?", "The art of arranging type to make written language legible and visually appealing", ["The art of designing fonts only", "The science of measuring text spacing", "A type of architectural lettering"]),
    ("What is 'the golden ratio'?", "A mathematical ratio of approximately 1.618 believed to create aesthetically pleasing proportions", ["The most expensive colour pigment", "The ratio of gold paint in a masterpiece", "A rule requiring gold in medieval paintings"]),
    ("What is a 'lithograph'?", "A type of print made by drawing on a flat surface and using the antipathy of grease and water", ["A type of print carved into a wooden block", "A print made by scratching into a metal plate", "A type of screen print using mesh"]),
    ("What is 'photorealism'?", "A style where paintings achieve such accuracy they look like photographs", ["Photography used as the basis for a painting", "Art combining photos and paintings", "Paintings printed photographically"]),
    ("What is a 'diptych'?", "An artwork in two panels, often hinged", ["A sculpture made of two materials", "A painting using two brush types", "A print made in exactly two colours"]),
    ("What is 'Renaissance humanism'?", "A philosophy placing human beings at the centre of intellectual and cultural life, reviving classical learning", ["A religious movement within the Renaissance", "A purely scientific approach to art", "A return to medieval craftsmanship"]),
    ("What is 'an icon' in religious art?", "A sacred image of a holy figure, especially in Eastern Orthodox tradition", ["A large altarpiece painting", "A tapestry depicting religious scenes", "A stone carving for a cathedral"]),
    ("What is the Tate Modern housed in?", "A converted Bankside Power Station on the Thames", ["A purpose-built modern building", "A former railway station", "A Victorian factory"]),
    ("What is 'graphic design'?", "Visual communication combining typography, images, and layout for print or digital media", ["Fine art painting for commercial purposes", "The design of comic books only", "The design of video game characters"]),
    ("What is Edward Hopper known for?", "Paintings of urban isolation and loneliness, such as Nighthawks", ["Abstract expressionist canvases", "Surrealist dreamscapes", "Impressionist seascapes"]),
    ("What is the artwork 'Nighthawks' by Edward Hopper?", "A painting of people in a diner at night, expressing urban loneliness", ["A sculpture of nocturnal birds", "A photograph of New York at night", "A print of city lights"]),
    ("What is 'plein air' painting?", "Painting outdoors in natural light rather than in a studio", ["Painting on unstretched canvas", "A watercolour technique using running water", "A technique of painting on glass"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("Who was Caravaggio?", "An Italian Baroque painter known for dramatic tenebrism and violent, realistic scenes", ["A Renaissance sculptor", "A Dutch Golden Age still life painter", "A French Rococo decorative painter"]),
    ("What is Caravaggio's distinctive lighting technique called?", "Tenebrism — extreme contrasts of light and dark, darker than chiaroscuro", ["Sfumato", "Chiaroscuro", "Impasto"]),
    ("What was the most important patron family of the Italian Renaissance?", "The Medici of Florence", ["The Sforza of Milan", "The Borghese of Rome", "The Este of Ferrara"]),
    ("Who painted The Night Watch?", "Rembrandt van Rijn", ["Johannes Vermeer", "Frans Hals", "Jan Steen"]),
    ("Where is The Night Watch displayed?", "Rijksmuseum, Amsterdam", ["Stedelijk Museum, Amsterdam", "Mauritshuis, The Hague", "Gemäldegalerie, Berlin"]),
    ("What is the Pre-Raphaelite Brotherhood?", "A Victorian British art group rejecting the academic tradition following Raphael, favouring medieval and early Renaissance style", ["A group of Italian artists before Raphael", "A movement against the Impressionists", "A group promoting Baroque art in England"]),
    ("What was the Bauhaus?", "A German design school (1919-1933) blending fine art, crafts, and modern industrial design", ["A French decorative arts movement", "A post-war German art revival", "An Austrian expressionist group"]),
    ("Who founded the Bauhaus?", "Walter Gropius", ["László Moholy-Nagy", "Paul Klee", "Mies van der Rohe"]),
    ("What is 'de Stijl'?", "A Dutch abstract art movement using primary colours, black, and white in strictly horizontal and vertical compositions", ["A German Expressionist movement", "A French Cubist offshoot", "A Belgian Symbolist movement"]),
    ("Who was Piet Mondrian?", "A Dutch artist known for geometric paintings using primary colours separated by black lines", ["A German Expressionist painter", "A French Fauvist", "A Belgian Symbolist"]),
    ("What is 'Fauvism'?", "An art movement using vivid, non-naturalistic colours and bold brushwork, led by Matisse", ["An art movement rejecting all colour", "A style using only black and white", "A movement imitating nature precisely"]),
    ("Who was Henri Matisse?", "A French artist known for joyful use of colour, cut-outs, and decorative compositions", ["A German Expressionist", "A Dutch abstract painter", "A Belgian Surrealist"]),
    ("What is 'Dada'?", "An anti-war movement rejecting rationalism and convention through absurdist, satirical art", ["A German Expressionist style", "A minimalist American movement", "A French decorative arts movement"]),
    ("What is a 'readymade' in art?", "An ordinary manufactured object designated as art by the artist, without modification", ["A painting completed in one session", "A sculpture cast from a ready-made mould", "A print reproduced from an original painting"]),
    ("Who is Marcel Duchamp?", "A French-American artist who revolutionised art with readymades like 'Fountain' (a urinal)", ["A Belgian Surrealist painter", "An American Abstract Expressionist", "A Swiss Dadaist sculptor"]),
    ("What is 'Abstract Expressionism'?", "A post-WWII American movement emphasising spontaneous, gestural, large-scale painting", ["A pre-war European abstract movement", "A British figurative painting group", "A graphic design movement of the 1950s"]),
    ("Who was Jackson Pollock?", "An American Abstract Expressionist known for drip painting on large canvases on the floor", ["A British sculptor known for bronze figures", "A German Expressionist print-maker", "A Canadian abstract colourist"]),
    ("Who was Mark Rothko?", "An American Abstract Expressionist known for large, luminous colour field paintings", ["An American sculptor", "A British colourist working in watercolour", "A German abstract painter"]),
    ("Who was Georgia O'Keeffe?", "An American modernist painter known for magnified flower paintings and New Mexico desert landscapes", ["A Canadian landscape painter", "A British portrait artist", "An Australian Aboriginal artist"]),
    ("Who was Diego Rivera?", "A Mexican muralist who created large-scale political frescoes celebrating Mexican culture and history", ["Frida Kahlo's rival", "A Colombian abstract sculptor", "A Brazilian photographer"]),
    ("What was Édouard Manet's famous controversial 1865 painting?", "Olympia — a nude woman staring confrontationally at the viewer", ["Le Déjeuner sur l'herbe", "A Bar at the Folies-Bergère", "The Luncheon on the Grass"]),
    ("Who was Gustave Courbet?", "A French Realist painter who depicted ordinary workers and rejected academic idealism", ["A French Romantic painter of battle scenes", "An Impressionist landscape painter", "A Symbolist portrait painter"]),
    ("What was the 'Salon des Refusés'?", "An 1863 Paris exhibition showing works rejected by the official French Salon", ["The annual exhibition of the French Royal Academy", "A private gallery opposing the Impressionists", "A government-funded alternative art school"]),
    ("Who was Paul Gauguin?", "A Post-Impressionist painter who left Europe for Tahiti, painting Polynesian people and life", ["A Dutch landscape painter who went to Indonesia", "A Belgian Symbolist painter", "A German Expressionist painter"]),
    ("Who was Paul Cézanne?", "A Post-Impressionist who used geometric simplification of form, directly influencing Cubism", ["A French Impressionist landscape painter", "A Pointillist painter", "A Divisionist sculptor"]),
    ("Who developed Cubism alongside Picasso?", "Georges Braque", ["Juan Gris", "Fernand Léger", "Robert Delaunay"]),
    ("What is 'Futurism'?", "An early 20th-century Italian movement celebrating speed, technology, violence, and modernity", ["A French movement rejecting industrial society", "A Russian movement celebrating peasant life", "A Spanish movement depicting the future in abstract shapes"]),
    ("Who was Kazimir Malevich?", "A Russian avant-garde artist who founded Suprematism, painting works like Black Square", ["A Soviet Social Realist painter", "A Russian Futurist sculptor", "A German Constructivist"]),
    ("What is 'Suprematism'?", "An abstract art movement based entirely on pure geometric forms and a limited range of colours", ["A movement proving art is supreme over science", "A Soviet propaganda art style", "A style using only supremely realistic images"]),
    ("What is a 'trompe-l'oeil'?", "A realistic painting technique creating the illusion that depicted objects are real and three-dimensional", ["A type of sculpture embedded in a wall", "A tapestry depicting scenes from life", "A collage using real objects and paint"]),
    ("What was the 'Armory Show' of 1913?", "An exhibition in New York that introduced European modernism, including Cubism and Fauvism, to America", ["An exhibition of American Realist painting in London", "The first exhibition of Impressionism in the USA", "An international arms manufacturer's art collection display"]),
    ("What is 'Arte Povera'?", "An Italian art movement using everyday, poor materials to challenge the art market and institutions", ["An Italian Baroque movement using expensive materials for religious art", "A post-WWII Italian decorative movement", "A movement using only found natural materials"]),
    ("What is 'Conceptual Art'?", "Art where the idea or concept behind a work is more important than its material or aesthetic execution", ["Art produced without any physical object", "Art that only exists as a concept and is never made", "A movement where artists make all their work themselves"]),
    ("Who is Sol LeWitt?", "An American artist who pioneered Conceptual and Minimal art, often using instructions carried out by others", ["An American Abstract Expressionist", "A British Pop artist", "A German Dadaist"]),
    ("What is 'Land Art' (Earthworks)?", "Art created in the natural landscape using materials such as earth, rocks, or vegetation", ["A Japanese garden art form", "A type of mural painted outdoors", "Art created with satellite imagery"]),
    ("Who created 'Spiral Jetty'?", "Robert Smithson — a large earthwork on the Great Salt Lake, Utah (1970)", ["Walter De Maria", "Michael Heizer", "Christo and Jeanne-Claude"]),
    ("What is 'photomontage'?", "An artwork created by combining multiple photographs or photographic elements", ["A photograph of a painting", "A darkroom technique for developing film", "A collage using newspaper clippings"]),
    ("Who was El Greco?", "A Greek-born painter who worked in Spain, known for elongated figures and intense spiritual intensity", ["A Spanish-born painter working in Greece", "An Italian painter working in Spain", "A Flemish painter working in Toledo"]),
    ("Who was Francisco Goya?", "A Spanish Romantic painter known for court portraits and disturbing late works like the Black Paintings", ["A Spanish Baroque sculptor", "A Neoclassical French painter", "A Spanish Impressionist"]),
    ("Who was J.M.W. Turner?", "A British Romantic painter known for atmospheric landscapes, seascapes, and elemental forces", ["A British Pre-Raphaelite painter", "A Scottish landscape photographer", "A British Neoclassical painter"]),
    ("What is 'The Hay Wain'?", "A famous 1821 landscape painting by John Constable depicting a rural English scene", ["A painting by Turner of a stormy sea", "A Romantic painting by Caspar David Friedrich", "A Dutch Golden Age painting by Hobbema"]),
    ("Who was Caspar David Friedrich?", "A German Romantic painter known for atmospheric, spiritual landscapes with solitary figures", ["An Austrian Expressionist", "A Swiss landscape watercolourist", "A Norwegian Symbolist painter"]),
    ("Who was Théodore Géricault?", "A French Romantic painter known for The Raft of the Medusa, depicting a real shipwreck disaster", ["A French Realist painter", "A Neoclassical history painter", "An Impressionist marine painter"]),
    ("What is Delacroix's most famous work?", "Liberty Leading the People (1830) — depicting the July Revolution in France", ["The Raft of the Medusa", "The Death of Sardanapalus", "Women of Algiers"]),
    ("What is a 'vanitas' painting?", "A still life symbolising the transience of life, featuring skulls, extinguished candles, and decaying flowers", ["A painting of a beautiful woman", "A portrait of a wealthy merchant", "A Dutch Golden Age seascape"]),
    ("What is 'Las Meninas' and who painted it?", "A 1656 painting by Diego Velázquez depicting the royal court with complex spatial and self-referential elements", ["A painting by El Greco", "A fresco by Raphael", "A painting by Zurbarán"]),
    ("Who was Diego Velázquez?", "The greatest Spanish painter of the 17th century, court painter to Philip IV", ["The most important Italian Baroque painter", "A Flemish portrait painter", "A Dutch Golden Age landscape painter"]),
    ("What is 'Social Realism' in art?", "Art depicting working-class life and social conditions in a realistic, often politically charged style", ["The Soviet state art style", "A French Romantic movement", "An American movement using only photographs"]),
    ("What is 'Socialist Realism'?", "The Soviet Union's state-mandated art style depicting socialist ideals heroically and accessibly", ["A French movement of social commentary", "An American realist style critical of capitalism", "A German propaganda art style"]),
    ("Who was Alfred Stieglitz?", "An American photographer who championed photography as fine art and promoted American modernism", ["The inventor of the Kodak camera", "The first photojournalist to win a Pulitzer Prize", "A British documentary photographer"]),
    ("Who invented the daguerreotype?", "Louis Daguerre", ["William Henry Fox Talbot", "Joseph Nicéphore Niépce", "Eadweard Muybridge"]),
    ("Who was Gustave Klimt?", "An Austrian Symbolist painter known for The Kiss and decorative, gold-leaf works", ["A German Expressionist", "A Czech Art Nouveau graphic designer", "A Swiss Symbolist painter"]),
    ("What is 'The Kiss' by Klimt?", "A 1907-08 painting of a couple embracing, decorated with gold leaf and ornate patterns", ["A marble sculpture", "A black and white photograph", "A mural in Vienna's opera house"]),
    ("Who was Egon Schiele?", "An Austrian Expressionist known for raw, distorted self-portraits and nudes", ["An Austrian Impressionist", "A German Symbolist", "A Czech Art Nouveau designer"]),
    ("What is 'photomontage'?", "An artwork made by combining cut-out photographs — used by Dadaists for political satire", ["A technique for developing double-exposure film", "A darkroom method for copying photos", "A digital photo editing technique"]),
    ("Who was William Morris?", "A British designer, artist, and craftsman who led the Arts and Crafts movement", ["A British Pre-Raphaelite painter", "An English watercolourist", "A British sculptor"]),
    ("What is the 'Turner Prize'?", "The UK's most prestigious contemporary art award, given annually to a British artist", ["An international prize for landscape painting", "A photography prize awarded in London", "A prize for the best Turner painting replica"]),
    ("Who is Damien Hirst?", "A British artist known for installations like a shark preserved in formaldehyde and spot paintings", ["A British street artist", "A German Neo-Expressionist", "A British video artist"]),
    ("What is Damien Hirst's 'The Physical Impossibility of Death...'?", "A 1991 work consisting of a tiger shark preserved in formaldehyde in a glass vitrine", ["A neon sign artwork", "A series of butterfly paintings", "A skull covered in diamonds"]),
    ("Who is Tracey Emin?", "A British artist known for confessional autobiographical works, including My Bed and embroidered textiles", ["A British photographer", "A British video installation artist", "A Scottish sculptor"]),
    ("What is 'the Young British Artists' (YBAs)?", "A loosely associated group of British artists who emerged in the late 1980s-90s via the Freeze exhibition", ["A government arts funding scheme", "A group of art students at the Royal College of Art", "An international group of young British-born artists"]),
    ("Who is Jeff Koons?", "An American artist known for large-scale stainless steel balloon animal sculptures and kitsch aesthetics", ["A British Pop artist", "A German Neo-Expressionist", "A French hyperrealist sculptor"]),
    ("What is 'performance art'?", "Art in which the artist's body and actions constitute the artwork, often in front of an audience", ["Art performed by trained actors", "A musical performance in a gallery", "A type of living sculpture"]),
    ("Who is Marina Abramović?", "A Serbian performance artist known for extreme endurance-based works exploring the limits of the body", ["A Croatian sculptor", "A Greek video artist", "A Romanian installation artist"]),
    ("What is 'installation art'?", "Large-scale, site-specific art that creates an immersive environment or experience in a space", ["Artwork installed on a museum wall", "Art that uses electrical installations", "Graffiti applied to an interior space"]),
    ("What is 'the Harlem Renaissance'?", "A 1920s-30s flourishing of African-American art, literature, and music centred in Harlem, New York", ["A 1960s civil rights mural movement", "A 1980s hip-hop art scene", "A 1910s Caribbean art movement"]),
    ("Who was Aaron Douglas?", "A leading visual artist of the Harlem Renaissance known for bold, geometric Afrocentric imagery", ["A Harlem photographer", "A jazz musician who also painted", "A Harlem poet who illustrated books"]),
    ("What is 'the Ashcan School'?", "Early 20th-century American realist painters depicting gritty urban street life in New York", ["An Abstract Expressionist group", "A Hudson River landscape school", "A group of American Impressionists"]),
    ("What is 'Warhol's Factory'?", "Andy Warhol's studio in New York, a collaborative space for art, film, and socialising (1962-1984)", ["A screen printing factory that manufactured his prints", "A gallery Warhol co-owned", "A TV studio where Warhol filmed his shows"]),
    ("What is 'appropriation art'?", "Art that quotes or directly reuses pre-existing images, objects, or styles from other artists or media", ["Art made from recycled materials", "Art created by copying Old Master paintings", "Art based on traditional folk motifs"]),
    ("Who was Cindy Sherman?", "An American photographer creating elaborate fictional self-portraits exploring cultural stereotypes and identity", ["An American documentary photographer", "A fashion photographer who created fine art", "An abstract photographer known for colour experiments"]),
    ("What is 'the White Cube' gallery concept?", "A neutral, white-walled gallery space that frames art as timeless and universal", ["A gallery that only shows white or monochrome art", "A gallery named after its white exterior", "An online gallery platform"]),
    ("What is 'Arte Povera' translated to?", "Poor Art — reflecting its use of everyday, cheap, or worthless materials", ["Popular Art", "Primitive Art", "Political Art"]),
    ("Who was Joseph Beuys?", "A German performance and installation artist who believed social sculpture could be used to transform society, famously stating 'everyone is an artist'", ["A German Expressionist painter", "A Swiss Dadaist", "A British conceptual artist"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is 'iconography' in art history?", "The study and identification of symbols, subjects, and themes in visual art", ["The history of icon painting in Eastern Orthodoxy", "The analysis of a work's formal qualities only", "The study of how art is made technically"]),
    ("What is 'iconoclasm'?", "The destruction of religious images, associated with Byzantine controversies of the 8th-9th centuries and the Protestant Reformation", ["The veneration of religious images", "The creation of sacred icons", "The cataloguing of religious art"]),
    ("What is 'provenance' in the art world?", "The documented ownership history of an artwork, crucial for authenticity, valuation, and legal ownership", ["The process of conserving a painting", "The technique used to create a work", "The subject matter of a painting"]),
    ("What is 'attribution' in art history?", "Assigning a work to a specific artist based on stylistic, technical, and documentary evidence", ["Giving a painting a title", "Dating a work using chemical analysis", "Estimating a work's market value"]),
    ("Who was Erwin Panofsky?", "A German art historian who developed iconological analysis interpreting deeper cultural meaning in art", ["A critic who founded formalist analysis", "An art historian who specialised in provenance", "A museum director who created the White Cube"]),
    ("What is 'iconology'?", "The deeper interpretation of cultural, symbolic, and historical meaning in art, beyond surface iconography", ["The physical study of how icons are painted", "A sub-branch of iconography focused on medieval art", "The science of reading pictorial symbols in Byzantine art"]),
    ("What is 'formalism' in art criticism?", "Critical analysis focusing exclusively on visual elements — form, colour, line, composition — independent of subject or context", ["Analysis prioritising the historical context of art", "Criticism that only applies formal rules from academic tradition", "Analysis of how art fits established genres"]),
    ("Who was John Berger and what is his significance?", "A British critic who popularised critical approaches to art through 'Ways of Seeing' (1972), examining how gender and power shape how we look at art", ["A British museum director who wrote on provenance", "An art historian who theorised Impressionism", "A critic who developed the formal analysis of abstraction"]),
    ("What is 'the male gaze' in art theory?", "The tendency of visual culture to present women as objects for a presumed male viewer, theorised by Laura Mulvey from cinema", ["A description of male artists painting male subjects", "The historical dominance of male artists in museum collections", "A style of figurative painting practised only by men"]),
    ("What is 'relational aesthetics'?", "A theory that art produces social interaction and human relations as its medium, developed by Nicolas Bourriaud", ["A theory of how colours relate to each other", "A formal analysis of how objects relate in a composition", "A theory of how art relates to architecture"]),
    ("What is 'the institutional critique'?", "Art that examines, questions, and often subverts the institutions (museums, galleries, markets) that define art", ["Art critical of political institutions", "A movement criticising academic art education", "An attack on patronage systems"]),
    ("What is 'disegno' vs 'colore' in the Renaissance?", "A central 16th-century debate between Florentine emphasis on drawing/design (disegno) and Venetian emphasis on colour (colore)", ["The debate between sculptors and painters", "The difference between fresco and oil painting", "The dispute between Florence and Venice over commission fees"]),
    ("What is 'sfumato'?", "Leonardo da Vinci's technique of softly blending tones and colours to eliminate sharp outlines, creating smoky transitions", ["A rapid, sketchy painting technique", "A varnishing method used to protect paintings", "A monochrome underpainting technique"]),
    ("What is 'pentimento'?", "Evidence of an earlier composition showing through the final paint surface, visible as the upper paint becomes more transparent with age", ["The final varnish layer on an oil painting", "Deliberate corrections an artist makes visible as art", "Damage to a painting's surface from age"]),
    ("What is 'grisaille'?", "A monochrome painting in greys simulating sculptural relief, used as underpainting or decorative effect", ["A technique of painting with a grey wash", "A style of painting using earth tones only", "A mural technique for outdoor surfaces"]),
    ("What is 'tempera'?", "A fast-drying painting medium using egg yolk as a binder, dominant in medieval and early Renaissance painting before oil painting", ["A hot-wax painting technique", "A type of watercolour using gum arabic", "A technique of painting into wet plaster"]),
    ("Who invented linear perspective in Western art?", "Filippo Brunelleschi, who demonstrated it c.1420 through famous panel experiments", ["Leon Battista Alberti", "Leonardo da Vinci", "Giotto di Bondone"]),
    ("Who codified linear perspective in theory?", "Leon Battista Alberti in 'Della Pittura' (On Painting, 1435)", ["Filippo Brunelleschi", "Giorgio Vasari", "Piero della Francesca"]),
    ("What is 'Mannerism'?", "A style c.1520-1600 characterised by artificial elegance, elongated figures, complex compositions, and rejection of High Renaissance balance", ["A style that faithfully imitates classical Roman art", "An art movement seeking naturalness over convention", "A style of landscape painting in Italy"]),
    ("What is 'the Grand Tour'?", "The 17th-18th century educational journey of northern European aristocrats through France and Italy to study art and antiquity", ["A 19th-century world tour for collecting non-Western art", "An 18th-century exhibition touring European capitals", "A 17th-century tour of Italian workshops for artists"]),
    ("What is 'Orientalism' in art and who critiqued it?", "Western artists' romanticised, stereotyped depiction of Eastern cultures, critiqued by Edward Said in 'Orientalism' (1978)", ["The Eastern influence on Western abstraction, critiqued by Clement Greenberg", "The use of Eastern motifs in Western decorative art, praised by scholars", "The study of Eastern art history, critiqued by feminist scholars"]),
    ("What is 'imprimatura'?", "A coloured transparent ground layer applied over gesso before painting, establishing the tonal base", ["A thick white ground applied to canvas", "The final transparent varnish layer", "A drying accelerant mixed into oil paint"]),
    ("What is 'glazing' in oil painting?", "Applying thin, transparent layers of paint over dried layers to modify colour and create luminosity", ["Applying a protective varnish to a finished painting", "Smoothing paint with a palette knife", "Applying paint thickly in one session"]),
    ("What is 'alla prima' painting?", "Completing a painting in one session while all paint layers are still wet, without waiting for layers to dry", ["Painting the primer layer very precisely", "Painting over an older work", "Painting extremely slowly to ensure precision"]),
    ("What is the 'Camera Obscura'?", "A dark box or room with a small aperture projecting an inverted image of the outside — used by artists as a compositional aid", ["The first photographic camera", "A dark room used for developing film", "A type of pinhole camera for astronomy"]),
    ("What is 'Fluxus'?", "An international avant-garde movement of the 1960s-70s blurring art, music, and everyday life through events and performances", ["A kinetic sculpture movement", "A post-minimalist American art group", "A radical architecture movement of the 1960s"]),
    ("What is 'Minimalism' in art?", "A late 20th-century movement using simple, geometric, industrial forms with no expressive content, questioning what art is", ["A style using as little paint as possible", "A decorative arts movement using minimal ornament", "A Japanese art philosophy imported to the West"]),
    ("Who was Donald Judd?", "An American Minimalist who created 'specific objects' — three-dimensional geometric forms in industrial materials", ["An American Abstract Expressionist painter", "A British Pop sculptor", "A German Conceptual artist"]),
    ("What is 'process art'?", "Art where the act of making — the process — is the subject of the work, often leaving visible traces of production", ["Art that emphasises narrative over form", "Art made using industrial manufacturing processes", "Art where the instructions are more important than the object"]),
    ("What is 'the Pictures Generation'?", "A 1980s group of New York artists (Sherman, Prince, Levine, Kruger) who critically appropriated mass media imagery", ["A 1970s group of photorealist painters", "A group of filmmakers who made fine art videos", "A group of photographers producing editorial images"]),
    ("What is 'hyperrealism'?", "A style of painting or sculpture achieving extraordinary photographic accuracy, surpassing photorealism in detail", ["Art making reality look more extreme and emotional", "A style combining hyperactive gestural brushwork with realism", "Photography of hyperreal or distorted subjects"]),
    ("What is 'the abject' in art theory?", "Material associated with bodily fluids, death, and decay that disturbs identity and social order, theorised by Julia Kristeva", ["A term for art that is morally offensive", "A Dadaist concept of meaningless objects", "The idea that shock is the primary purpose of contemporary art"]),
    ("What is 'mimesis'?", "The concept of art as imitation of reality, originating with Plato and Aristotle", ["The memory or trace left by an artist in a work", "The symbolic meaning embedded in art", "The emotional response provoked by art"]),
    ("What is 'the sublime' in Kantian aesthetics?", "An overwhelming experience of nature or art that exceeds our capacity to comprehend it, producing a mix of terror and elevation", ["The experience of perfect beauty and harmony", "A feeling of peace and calm before a great landscape", "The aesthetic experience of small, exquisite objects"]),
    ("What is 'Gesamtkunstwerk'?", "Richard Wagner's concept of a total artwork integrating music, drama, poetry, and visual art into a unified whole", ["An artwork using all available materials", "A collaborative work produced by an entire community", "A single artwork made over an entire artist's lifetime"]),
    ("What is 'the Aesthetic Movement'?", "A late 19th-century British movement prioritising beauty and 'art for art's sake' over moral or social purpose", ["A scientific movement studying aesthetic perception", "A movement promoting decorative art in museums", "A movement combining aesthetic philosophy and politics"]),
    ("What was 'straight photography' and who championed it?", "Photography embracing the medium's mechanical precision with sharp, unmanipulated images, championed by Ansel Adams and Edward Weston", ["Photography using straight lines as the only compositional tool", "A photojournalism style focusing on unposed subjects", "A style using minimal cropping in the darkroom"]),
    ("What is the 'zone system' in photography?", "Ansel Adams' method for precisely controlling the tonal range in black-and-white photography from darkest shadows (Zone 0) to brightest highlights (Zone X)", ["A system for dividing a photograph into compositional zones", "A dark room chemical process controlling contrast", "A digital colour grading system"]),
    ("Who was Dorothea Lange?", "An American documentary photographer known for Migrant Mother (1936), taken during the Great Depression", ["An American portrait photographer for Vogue", "A photojournalist who covered WWII", "A street photographer in New York in the 1940s"]),
    ("What is 'the decisive moment' in photography?", "Henri Cartier-Bresson's concept of the perfect instant that synthesises the peak of action, geometry, and meaning in a photograph", ["The moment the shutter is released regardless of content", "The post-processing moment when a photo achieves its final form", "The moment a photographer decides to take a picture"]),
    ("What is 'new topographics'?", "A 1975 photography movement depicting mundane American suburban and industrial landscapes without romanticism", ["A style of aerial landscape photography", "A documentary photography of new urban planning", "A movement celebrating American natural wilderness"]),
    ("What is 'the quattrocento'?", "The 1400s — the 15th century — in Italian art, encompassing the Early Renaissance", ["The 14th century in Italian art", "The 16th century High Renaissance", "The 17th century Baroque period"]),
    ("What is 'the cinquecento'?", "The 1500s — the 16th century — in Italian art, the period of the High Renaissance and Mannerism", ["The 15th century", "The 17th century", "The 14th century"]),
    ("Who was Giotto di Bondone?", "An Italian Proto-Renaissance painter often called the father of Western art for breaking from flat Byzantine conventions", ["The founder of the Venetian school of painting", "The first Renaissance sculptor", "A Gothic architect"]),
    ("What is 'the vanishing point'?", "The point on the horizon line where parallel lines appear to converge in a linear perspective composition", ["The point where a painting becomes illegible from distance", "The point in a painting with the most detail", "The lightest point in a composition"]),
    ("What is 'foreshortening'?", "A perspective technique making a form appear shorter than it is by depicting it at a sharp angle towards the viewer", ["Making a figure appear taller than surrounding figures", "Using shadows to create a sense of depth", "Painting distant objects in pale, hazy colours"]),
    ("What is 'the Nazarene movement' in art?", "Early 19th-century German and Austrian painters in Rome who sought to revive the spirituality and simplicity of medieval religious art", ["An Israeli art movement", "A movement reviving Baroque religious imagery", "A French movement honouring the Biblical city of Nazareth"]),
    ("What is the 'Salon des Indépendants'?", "A Paris exhibition from 1884 with no jury and no prizes, open to any artist — a democratic alternative to the official Salon", ["The first Impressionist exhibition", "An exhibition exclusively for women artists", "An official government art exhibition"]),
    ("What is 'Neo-Expressionism'?", "A late 1970s-80s revival of painterly, figurative, emotionally charged painting reacting against Conceptual and Minimal art", ["A movement reviving German Expressionism exactly", "A movement that added digital elements to Expressionism", "A purely academic revival of Expressionist technique"]),
    ("Who was Anselm Kiefer?", "A German Neo-Expressionist known for monumental paintings on German history, mythology, and the Holocaust", ["A German photographer documenting post-war Germany", "A German sculptor working in bronze", "An Austrian Neo-Expressionist painter"]),
    ("What is 'the Barbizon School'?", "A mid-19th-century group of French landscape painters working directly from nature in the Forest of Fontainebleau, preceding Impressionism", ["A group of Romantic history painters", "An academic landscape school in Paris", "A movement of Dutch landscape painters who influenced France"]),
    ("What is a 'palimpsest'?", "A manuscript or surface where earlier writing has been erased but remains visible; in art, layers beneath the surface of a painting", ["A final version of a painting after all revisions", "A document detailing an artist's intentions", "A diagram of a painting's compositional structure"]),
    ("What is 'the Salon' in French art history?", "The official, jury-selected annual exhibition of the French Royal Academy of Painting and Sculpture, the main venue for art from 1667 to the late 19th century", ["An informal gathering of artists in Paris", "A private exhibition of Impressionist work", "The French government's art purchasing programme"]),
    ("What is 'Pictorialism' in photography?", "An art photography movement of c.1885-1920 treating photographs as fine art through soft focus, manipulation, and printing techniques", ["Documentary photography emphasising content", "A movement of street photographers", "Early colour photography experimentation"]),
    ("What is 'the Golden Section' (phi) in art?", "A ratio of approximately 1.618 where a line is divided so the shorter segment relates to the longer as the longer relates to the whole — believed to produce ideal proportions", ["The ratio of gold pigment used in icon painting", "A rule requiring paintings to be square", "A colour theory about complementary colour ratios"]),
    ("What is 'ekphrasis'?", "A literary description of a visual work of art, making the visual experience available through words", ["The study of art historical epochs", "A form of art criticism using numbers and measurements", "A type of commission where the artist follows a poet's vision"]),
    ("What is 'the social function of art' debate?", "The tension between art serving political, moral, or social purposes and the autonomy of art as purely aesthetic", ["A debate about whether art should be free or paid for", "A discussion about museums' responsibilities", "A debate about whether art can document history accurately"]),
    ("What is 'the death of the author' in art theory?", "Roland Barthes' concept that the artist's intentions should not determine a work's meaning — meaning is produced by the reader/viewer", ["A legal term for art produced after an artist's death", "A postmodern movement removing signatures from artworks", "The decline of the artist as a cultural figure"]),
    ("What is 'postmodernism' in art?", "A broad late 20th-century tendency questioning grand narratives, mixing styles and periods, embracing irony, pastiche, and cultural pluralism", ["A movement that came after Modernism using traditional techniques", "A return to realistic painting after abstract art", "A movement that simply rejected all Modernist art"]),
    ("What is 'deconstruction' applied to art?", "Derrida's philosophical approach questioning binary oppositions (e.g., high/low art, original/copy) in art to reveal hidden assumptions", ["Physically disassembling artworks for conservation", "Analysing the materials used in a painting", "A curatorial method of breaking up permanent collections"]),
    ("What is 'the Pictures Generation' artwork by Sherrie Levine?", "Rephotographing Walker Evans' Depression-era photographs and presenting them as her own — challenging originality and authorship", ["Creating collages from fashion magazine covers", "Painting oversized reproductions of Abstract Expressionist works", "Sculpting replicas of Minimalist art"]),
    ("What is 'differential analysis' in art conservation?", "Using multispectral and X-ray imaging to reveal underdrawings, pentimenti, and changes in a work", ["A method of comparing multiple works by the same artist", "A statistical method for calculating auction prices", "A technique for analysing pigment composition"]),
    ("What is 'the Venice Biennale'?", "The world's most prestigious international contemporary art exhibition, held in Venice every two years since 1895", ["An annual contemporary art fair in Venice", "An exhibition of Venetian Renaissance art held biannually", "A commercial art fair in Venice held every year"]),
    ("What is 'deaccession' in museum practice?", "The formal removal of an object from a museum's permanent collection, often to sell or transfer it", ["The process of cataloguing new acquisitions", "The storage of art not on permanent display", "The loan of works to other institutions"]),
    ("What is 'the aura' of an artwork as theorised by Walter Benjamin?", "The unique, irreplaceable quality of an original work tied to its presence in time and space, diminished by mechanical reproduction", ["The physical glow visible around paintings in dim light", "The critical reputation surrounding a masterpiece", "The spiritual feeling produced by sacred art"]),
    ("What is 'the culture industry' as described by Adorno and Horkheimer?", "The system of mass-produced cultural products that manipulate mass consciousness and suppress critical thinking", ["Government funding of the arts", "Corporate sponsorship of museums", "The global market for contemporary art"]),
    ("What is 'negative space' in composition?", "The space around and between the subjects of an image, which can itself become a positive compositional element", ["Shadow areas that define form", "The unfinished portions of a painting", "A colour value below mid-tone"]),
    ("What is 'orthographic projection'?", "A method of representing a 3D object in 2D with no perspective distortion, used in technical and architectural drawing", ["A type of aerial photography", "A method of projecting slides for art classes", "A painting technique creating the illusion of depth"]),
    ("What is 'the trecento'?", "The 14th century (1300s) in Italian art — the Proto-Renaissance period including Giotto", ["The 13th century Gothic period in Italy", "The 15th century Early Renaissance", "The 16th century High Renaissance"]),
    ("What is 'the Omega Workshops'?", "A British decorative arts collective (1913-1919) founded by Roger Fry, promoting Post-Impressionist design in furniture, textiles, and pottery", ["The final phase of the Arts and Crafts movement", "A government arts funding programme in WWI", "A London gallery promoting Cubism"]),
    ("What is 'the Bloomsbury Group' in relation to art?", "A group of British intellectuals including Roger Fry and Vanessa Bell who promoted Post-Impressionism in Britain and questioned Victorian morality in culture", ["A group of British Impressionist painters", "A collective of British modernist sculptors", "A literary group with no connection to visual art"]),
    ("What is 'the Prix de Rome'?", "A French scholarship awarding artists a stay at the French Academy in Rome to study classical art", ["A prize for the best painting shown at the Paris Salon", "An Italian government award for foreign artists", "A prize given annually by the Louvre"]),
    ("What is 'the Gesamtkunstwerk' applied in architecture?", "The concept of a building as a total artwork unifying architecture, interior design, painting, and sculpture — applied in Art Nouveau buildings", ["A building designed entirely by one artist", "A building whose facade is covered in murals", "A government building housing multiple art collections"]),
    ("What is 'cloisonnism'?", "A Post-Impressionist technique of bold outlines separating areas of flat colour, developed by Gauguin and Émile Bernard", ["A stained glass technique applied to painting", "A type of Japanese woodblock print technique", "A method of painting in thin, transparent washes"]),
    ("What is 'the Haitian Revolution's influence on art'?", "It produced a vibrant tradition of Haitian Vodou-inspired painting and sculpture, later recognised internationally as 'naïve' or 'primitive' art", ["It resulted in the French donating their art collection to Haiti", "It created a movement of protest art across the Caribbean", "It inspired a Romantic genre of liberation paintings in France"]),
    ("What is 'the Canon' in art history?", "The selective tradition of artists and works regarded as the most important, historically shaped by Western, male-centric institutions and now challenged by feminist and postcolonial critique", ["The rules of proportion set by Polykleitos in ancient Greece", "The official curriculum of fine art academies", "The list of works in any given museum's permanent collection"]),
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
                raise ValueError(f"Need exactly 4 options: {text!r}")
            if len(set(options)) != 4:
                raise ValueError(f"Duplicate option: {text!r} -> {options}")
            rng.shuffle(options)
            order += 1
            out.append({
                "text": text, "options": options,
                "correctIndex": options.index(correct),
                "difficulty": level, "level": level, "order": order,
                "categoryId": CATEGORY_ID,
                "explanation": f"The correct answer is {correct}.",
                "hint": f"{level.capitalize()} art question.",
                "active": True, "createdBy": "seed_art_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0:0,1:0,2:0,3:0}
    for q in questions: dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} art questions.")
    print(f"correctIndex distribution -> A:{dist[0]}  B:{dist[1]}  C:{dist[2]}  D:{dist[3]}")
    print("difficulty -> easy:%d  medium:%d  hard:%d" % (len(EASY), len(MEDIUM), len(HARD)))
    if args.dry_run:
        for q in questions[:5]:
            print(f"  [{q['difficulty']}] {q['text']}  (answer={chr(65+q['correctIndex'])})")
        print("Dry run - nothing written."); return

    cred = credentials.Certificate(args.service)
    firebase_admin.initialize_app(cred)
    db = firestore.client()
    cat_ref = db.collection("Categories").document(CATEGORY_ID)
    cat_ref.set({"name": CATEGORY_NAME, "active": True, "questionCount": len(questions), "updatedAt": firestore.SERVER_TIMESTAMP}, merge=True)
    q_ref = cat_ref.collection("Questions")
    if args.wipe:
        deleted = sum(1 for d in q_ref.stream() if d.reference.delete() or True)
        print(f"Wiped {deleted} existing art questions.")
    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(q_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} art questions to Categories/{CATEGORY_ID}/Questions.")

if __name__ == "__main__":
    main()