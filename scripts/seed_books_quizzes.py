#!/usr/bin/env python3
"""Seed 300 BOOKS trivia questions into Firestore (easy -> hard, mixed answer index).

Writes to:  Categories/books/Questions/{docId}

USAGE
-----
    pip install firebase-admin
    python scripts/seed_books_quizzes.py --service service.json --dry-run
    python scripts/seed_books_quizzes.py --service service.json --wipe
"""

from __future__ import annotations

import argparse
import random
import re
from typing import List, Tuple

import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "books"
CATEGORY_NAME = "Books"
SHUFFLE_SEED = 20241101

EASY: List[Tuple[str, str, List[str]]] = [
    ("Who wrote the Harry Potter series?", "J.K. Rowling", ["J.R.R. Tolkien", "Roald Dahl", "C.S. Lewis"]),
    ("What is the first book in the Harry Potter series?", "Harry Potter and the Philosopher's Stone", ["Harry Potter and the Chamber of Secrets", "Harry Potter and the Prisoner of Azkaban", "Harry Potter and the Goblet of Fire"]),
    ("Who wrote 'The Lord of the Rings'?", "J.R.R. Tolkien", ["J.K. Rowling", "C.S. Lewis", "George R.R. Martin"]),
    ("Who wrote 'The Chronicles of Narnia'?", "C.S. Lewis", ["J.R.R. Tolkien", "Roald Dahl", "Philip Pullman"]),
    ("What is the magical land entered through a wardrobe in C.S. Lewis's series?", "Narnia", ["Middle-earth", "Neverland", "Wonderland"]),
    ("Who wrote 'Charlie and the Chocolate Factory'?", "Roald Dahl", ["J.K. Rowling", "Enid Blyton", "A.A. Milne"]),
    ("Who wrote 'Romeo and Juliet'?", "William Shakespeare", ["Geoffrey Chaucer", "Christopher Marlowe", "Ben Jonson"]),
    ("Who wrote 'Hamlet'?", "William Shakespeare", ["Christopher Marlowe", "Ben Jonson", "John Webster"]),
    ("Who wrote 'Pride and Prejudice'?", "Jane Austen", ["Charlotte Brontë", "Emily Brontë", "Mary Shelley"]),
    ("What is the name of the main character in 'Pride and Prejudice'?", "Elizabeth Bennet", ["Jane Bennet", "Emma Woodhouse", "Anne Elliot"]),
    ("Who wrote '1984'?", "George Orwell", ["Aldous Huxley", "Ray Bradbury", "H.G. Wells"]),
    ("Who wrote 'Animal Farm'?", "George Orwell", ["Aldous Huxley", "Ernest Hemingway", "John Steinbeck"]),
    ("Who wrote 'To Kill a Mockingbird'?", "Harper Lee", ["Toni Morrison", "Maya Angelou", "Flannery O'Connor"]),
    ("What is the name of the lawyer narrator in 'To Kill a Mockingbird'?", "Atticus Finch", ["Scout Finch", "Jem Finch", "Arthur Radley"]),
    ("Who wrote 'The Great Gatsby'?", "F. Scott Fitzgerald", ["Ernest Hemingway", "William Faulkner", "John Steinbeck"]),
    ("Who wrote 'Of Mice and Men'?", "John Steinbeck", ["Ernest Hemingway", "F. Scott Fitzgerald", "William Faulkner"]),
    ("Who wrote 'The Catcher in the Rye'?", "J.D. Salinger", ["John Updike", "Philip Roth", "Jack Kerouac"]),
    ("What is the name of the teenage narrator in 'The Catcher in the Rye'?", "Holden Caulfield", ["Tom Sawyer", "Huckleberry Finn", "Pip"]),
    ("Who wrote 'Adventures of Huckleberry Finn'?", "Mark Twain", ["Jack London", "Bret Harte", "O. Henry"]),
    ("Who wrote 'The Adventures of Tom Sawyer'?", "Mark Twain", ["Jack London", "O. Henry", "Ambrose Bierce"]),
    ("Who wrote 'Moby Dick'?", "Herman Melville", ["Nathaniel Hawthorne", "Edgar Allan Poe", "Henry David Thoreau"]),
    ("What creature is Captain Ahab obsessed with hunting in 'Moby Dick'?", "A white whale", ["A giant squid", "A sea serpent", "A shark"]),
    ("Who wrote 'War and Peace'?", "Leo Tolstoy", ["Fyodor Dostoevsky", "Anton Chekhov", "Ivan Turgenev"]),
    ("Who wrote 'Crime and Punishment'?", "Fyodor Dostoevsky", ["Leo Tolstoy", "Ivan Turgenev", "Nikolai Gogol"]),
    ("Who wrote 'The Diary of a Young Girl'?", "Anne Frank", ["Corrie ten Boom", "Elie Wiesel", "Hannah Senesh"]),
    ("Who wrote 'Charlotte's Web'?", "E.B. White", ["Roald Dahl", "A.A. Milne", "Beatrix Potter"]),
    ("Who wrote 'Where the Wild Things Are'?", "Maurice Sendak", ["Dr. Seuss", "Eric Carle", "Shel Silverstein"]),
    ("Who created the character Winnie the Pooh?", "A.A. Milne", ["Beatrix Potter", "Roald Dahl", "Lewis Carroll"]),
    ("Who wrote 'Alice's Adventures in Wonderland'?", "Lewis Carroll", ["A.A. Milne", "Roald Dahl", "J.M. Barrie"]),
    ("What do we call the imaginary land Alice falls into in 'Alice's Adventures in Wonderland'?", "Wonderland", ["Neverland", "Narnia", "Oz"]),
    ("Who wrote 'Peter Pan'?", "J.M. Barrie", ["Lewis Carroll", "A.A. Milne", "Roald Dahl"]),
    ("What is the name of the island in 'Peter Pan' where the lost boys live?", "Neverland", ["Wonderland", "Narnia", "Treasure Island"]),
    ("Who wrote 'Treasure Island'?", "Robert Louis Stevenson", ["Daniel Defoe", "Jonathan Swift", "H.G. Wells"]),
    ("Who wrote 'Robinson Crusoe'?", "Daniel Defoe", ["Jonathan Swift", "Robert Louis Stevenson", "Henry Fielding"]),
    ("Who wrote 'Gulliver's Travels'?", "Jonathan Swift", ["Daniel Defoe", "Henry Fielding", "Samuel Johnson"]),
    ("Who wrote 'Dracula'?", "Bram Stoker", ["Mary Shelley", "Arthur Conan Doyle", "H.G. Wells"]),
    ("Who wrote 'Frankenstein'?", "Mary Shelley", ["Bram Stoker", "H.G. Wells", "Edgar Allan Poe"]),
    ("Who wrote 'Sherlock Holmes'?", "Arthur Conan Doyle", ["Agatha Christie", "Dorothy L. Sayers", "G.K. Chesterton"]),
    ("What is Sherlock Holmes's address?", "221B Baker Street", ["10 Downing Street", "4 Privet Drive", "1 Abbey Road"]),
    ("Who wrote 'And Then There Were None'?", "Agatha Christie", ["Arthur Conan Doyle", "Dorothy L. Sayers", "P.D. James"]),
    ("Who wrote 'Wuthering Heights'?", "Emily Brontë", ["Charlotte Brontë", "Jane Austen", "George Eliot"]),
    ("Who wrote 'Jane Eyre'?", "Charlotte Brontë", ["Emily Brontë", "Jane Austen", "George Eliot"]),
    ("Who wrote 'Middlemarch'?", "George Eliot", ["Jane Austen", "Charlotte Brontë", "Thomas Hardy"]),
    ("Who wrote 'A Tale of Two Cities'?", "Charles Dickens", ["Thomas Hardy", "William Makepeace Thackeray", "Anthony Trollope"]),
    ("Who wrote 'Great Expectations'?", "Charles Dickens", ["William Makepeace Thackeray", "George Eliot", "Thomas Hardy"]),
    ("What is the name of the orphan boy who is the main character of 'Great Expectations'?", "Pip", ["Oliver Twist", "David Copperfield", "Nicholas Nickleby"]),
    ("Who wrote 'Oliver Twist'?", "Charles Dickens", ["Thomas Hardy", "William Makepeace Thackeray", "Anthony Trollope"]),
    ("Who wrote 'Don Quixote'?", "Miguel de Cervantes", ["Gabriel García Márquez", "Jorge Luis Borges", "Federico García Lorca"]),
    ("Who wrote 'Brave New World'?", "Aldous Huxley", ["George Orwell", "Ray Bradbury", "H.G. Wells"]),
    ("Who wrote 'Fahrenheit 451'?", "Ray Bradbury", ["George Orwell", "Aldous Huxley", "H.G. Wells"]),
    ("What does the number 451 in 'Fahrenheit 451' refer to?", "The temperature at which paper burns", ["A year in history", "The number of banned books", "A page number"]),
    ("Who wrote 'The Hunger Games'?", "Suzanne Collins", ["Veronica Roth", "James Dashner", "Rick Riordan"]),
    ("Who wrote 'Divergent'?", "Veronica Roth", ["Suzanne Collins", "James Dashner", "Holly Black"]),
    ("Who wrote 'Twilight'?", "Stephenie Meyer", ["Cassandra Clare", "P.C. Cast", "Richelle Mead"]),
    ("Who wrote 'The Da Vinci Code'?", "Dan Brown", ["James Patterson", "John Grisham", "Michael Crichton"]),
    ("Who wrote 'Gone with the Wind'?", "Margaret Mitchell", ["Harper Lee", "Truman Capote", "William Faulkner"]),
    ("Who wrote 'The Old Man and the Sea'?", "Ernest Hemingway", ["John Steinbeck", "F. Scott Fitzgerald", "William Faulkner"]),
    ("Who wrote 'East of Eden'?", "John Steinbeck", ["Ernest Hemingway", "F. Scott Fitzgerald", "William Faulkner"]),
    ("Who wrote 'The Sound and the Fury'?", "William Faulkner", ["John Steinbeck", "Ernest Hemingway", "Flannery O'Connor"]),
    ("Who wrote 'Beloved'?", "Toni Morrison", ["Alice Walker", "Maya Angelou", "Zora Neale Hurston"]),
    ("Who wrote 'The Color Purple'?", "Alice Walker", ["Toni Morrison", "Maya Angelou", "Zora Neale Hurston"]),
    ("Who wrote 'One Hundred Years of Solitude'?", "Gabriel García Márquez", ["Jorge Luis Borges", "Mario Vargas Llosa", "Isabel Allende"]),
    ("What literary genre is 'One Hundred Years of Solitude' most associated with?", "Magical realism", ["Science fiction", "Gothic fiction", "Surrealism"]),
    ("Who wrote 'The Hitchhiker's Guide to the Galaxy'?", "Douglas Adams", ["Terry Pratchett", "Neil Gaiman", "Terry Brooks"]),
    ("What is the answer to life, the universe, and everything in 'The Hitchhiker's Guide to the Galaxy'?", "42", ["7", "0", "Infinity"]),
    ("Who wrote the 'Discworld' series?", "Terry Pratchett", ["Douglas Adams", "Neil Gaiman", "Robert Asprin"]),
    ("Who wrote 'Good Omens'?", "Terry Pratchett and Neil Gaiman", ["Douglas Adams and Terry Pratchett", "Neil Gaiman and Philip Pullman", "Robin Hobb and Terry Brooks"]),
    ("Who wrote 'American Gods'?", "Neil Gaiman", ["Terry Pratchett", "Philip Pullman", "Joe Hill"]),
    ("Who wrote 'His Dark Materials' trilogy?", "Philip Pullman", ["C.S. Lewis", "J.R.R. Tolkien", "Neil Gaiman"]),
    ("Who wrote 'The Hobbit'?", "J.R.R. Tolkien", ["C.S. Lewis", "J.K. Rowling", "Lloyd Alexander"]),
    ("What is the name of the dragon in 'The Hobbit'?", "Smaug", ["Falkor", "Toothless", "Draco"]),
    ("Who wrote 'A Song of Ice and Fire' (the series behind Game of Thrones)?", "George R.R. Martin", ["J.R.R. Tolkien", "Robert Jordan", "Patrick Rothfuss"]),
    ("Who wrote 'The Name of the Wind'?", "Patrick Rothfuss", ["George R.R. Martin", "Robert Jordan", "Brandon Sanderson"]),
    ("Who wrote 'The Wheel of Time' series?", "Robert Jordan", ["Brandon Sanderson", "George R.R. Martin", "Terry Brooks"]),
    ("Who wrote 'Dune'?", "Frank Herbert", ["Isaac Asimov", "Arthur C. Clarke", "Philip K. Dick"]),
    ("What is the name of the desert planet in 'Dune'?", "Arrakis", ["Tatooine", "Jakku", "Bespin"]),
    ("Who wrote the 'Foundation' series?", "Isaac Asimov", ["Arthur C. Clarke", "Frank Herbert", "Philip K. Dick"]),
    ("Who wrote '2001: A Space Odyssey'?", "Arthur C. Clarke", ["Isaac Asimov", "Frank Herbert", "Ray Bradbury"]),
    ("Who wrote 'The Time Machine'?", "H.G. Wells", ["Jules Verne", "Arthur C. Clarke", "Isaac Asimov"]),
    ("Who wrote 'Twenty Thousand Leagues Under the Sea'?", "Jules Verne", ["H.G. Wells", "Arthur C. Clarke", "Jack London"]),
    ("Who wrote 'Call of the Wild'?", "Jack London", ["Mark Twain", "Stephen Crane", "O. Henry"]),
    ("Who wrote 'The Jungle Book'?", "Rudyard Kipling", ["Jack London", "Robert Louis Stevenson", "H.G. Wells"]),
    ("What is the name of the boy raised by wolves in 'The Jungle Book'?", "Mowgli", ["Baloo", "Bagheera", "Akela"]),
    ("Who wrote 'Little Women'?", "Louisa May Alcott", ["Harriet Beecher Stowe", "Kate Chopin", "Edith Wharton"]),
    ("Who wrote 'Uncle Tom's Cabin'?", "Harriet Beecher Stowe", ["Louisa May Alcott", "Kate Chopin", "Willa Cather"]),
    ("Who wrote 'The Wizard of Oz'?", "L. Frank Baum", ["Lewis Carroll", "J.M. Barrie", "Roald Dahl"]),
    ("Who wrote 'The Secret Garden'?", "Frances Hodgson Burnett", ["Louisa May Alcott", "Beatrix Potter", "E. Nesbit"]),
    ("Who wrote 'A Christmas Carol'?", "Charles Dickens", ["Thomas Hardy", "William Thackeray", "Anthony Trollope"]),
    ("What is the name of the miser in 'A Christmas Carol'?", "Ebenezer Scrooge", ["Bob Cratchit", "Jacob Marley", "Tiny Tim"]),
    ("Who wrote 'The Phantom of the Opera'?", "Gaston Leroux", ["Victor Hugo", "Alexandre Dumas", "Émile Zola"]),
    ("Who wrote 'Les Misérables'?", "Victor Hugo", ["Alexandre Dumas", "Gustave Flaubert", "Émile Zola"]),
    ("Who wrote 'The Three Musketeers'?", "Alexandre Dumas", ["Victor Hugo", "Gustave Flaubert", "Stendhal"]),
    ("Who wrote 'Madame Bovary'?", "Gustave Flaubert", ["Émile Zola", "Stendhal", "Honoré de Balzac"]),
    ("Who wrote 'The Count of Monte Cristo'?", "Alexandre Dumas", ["Victor Hugo", "Émile Zola", "Stendhal"]),
    ("Who wrote 'Germinal'?", "Émile Zola", ["Gustave Flaubert", "Victor Hugo", "Honoré de Balzac"]),
    ("What is the term for a novel's main character?", "Protagonist", ["Antagonist", "Narrator", "Foil"]),
    ("What is the term for a character who contrasts with the protagonist?", "Foil", ["Antagonist", "Narrator", "Protagonist"]),
    ("Who wrote 'The Picture of Dorian Gray'?", "Oscar Wilde", ["Arthur Conan Doyle", "H.G. Wells", "George Bernard Shaw"]),
    ("Who wrote 'Sense and Sensibility'?", "Jane Austen", ["Charlotte Brontë", "George Eliot", "Edith Wharton"]),
    ("Who wrote 'The Outsiders'?", "S.E. Hinton", ["John Knowles", "Robert Cormier", "Paul Zindel"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What prize is given annually to the best new novel written in English published in the UK?", "Booker Prize", ["Pulitzer Prize", "National Book Award", "Costa Book Award"]),
    ("Who won the first Booker Prize in 1969?", "P.H. Newby", ["V.S. Naipaul", "Bernice Rubens", "Iris Murdoch"]),
    ("What author has won the Booker Prize twice: for 'Wolf Hall' and 'Bring Up the Bodies'?", "Hilary Mantel", ["Margaret Atwood", "Peter Carey", "J.M. Coetzee"]),
    ("What South African author won the Nobel Prize in Literature in 2003?", "J.M. Coetzee", ["Nadine Gordimer", "Doris Lessing", "Chinua Achebe"]),
    ("Who won the Nobel Prize in Literature in 1993?", "Toni Morrison", ["Alice Walker", "Maya Angelou", "Gloria Naylor"]),
    ("Who won the Nobel Prize in Literature in 2021?", "Abdulrazak Gurnah", ["Olga Tokarczuk", "Annie Ernaux", "Han Kang"]),
    ("Who won the Nobel Prize in Literature in 2022?", "Annie Ernaux", ["Abdulrazak Gurnah", "Han Kang", "Jon Fosse"]),
    ("Who won the Nobel Prize in Literature in 2024?", "Han Kang", ["Jon Fosse", "Olga Tokarczuk", "Maryse Condé"]),
    ("What Polish author won the Nobel Prize in Literature in 2018?", "Olga Tokarczuk", ["Wisława Szymborska", "Czesław Miłosz", "Stanisław Lem"]),
    ("What Norwegian dramatist won the Nobel Prize in Literature in 2023?", "Jon Fosse", ["Henrik Ibsen", "Knut Hamsun", "Sigrid Undset"]),
    ("Who wrote 'Midnight's Children'?", "Salman Rushdie", ["Arundhati Roy", "Amitav Ghosh", "Vikram Seth"]),
    ("What Salman Rushdie novel caused worldwide controversy and a fatwa?", "The Satanic Verses", ["Midnight's Children", "Shame", "The Moor's Last Sigh"]),
    ("Who wrote 'The God of Small Things'?", "Arundhati Roy", ["Salman Rushdie", "Vikram Seth", "Jhumpa Lahiri"]),
    ("Who wrote 'The Kite Runner'?", "Khaled Hosseini", ["Mohsin Hamid", "Azar Nafisi", "Khalil Gibran"]),
    ("Who wrote 'A Thousand Splendid Suns'?", "Khaled Hosseini", ["Mohsin Hamid", "Elif Shafak", "Azar Nafisi"]),
    ("Who wrote 'Things Fall Apart'?", "Chinua Achebe", ["Ngũgĩ wa Thiong'o", "Wole Soyinka", "Ama Ata Aidoo"]),
    ("What is the setting of 'Things Fall Apart'?", "Nigeria", ["Kenya", "Ghana", "South Africa"]),
    ("Who wrote 'Disgrace'?", "J.M. Coetzee", ["Nadine Gordimer", "Alan Paton", "André Brink"]),
    ("Who wrote 'Cry, the Beloved Country'?", "Alan Paton", ["Nadine Gordimer", "J.M. Coetzee", "Olive Schreiner"]),
    ("Who wrote 'Half of a Yellow Sun'?", "Chimamanda Ngozi Adichie", ["Chinua Achebe", "Ngũgĩ wa Thiong'o", "Ben Okri"]),
    ("Who wrote 'Purple Hibiscus'?", "Chimamanda Ngozi Adichie", ["Sefi Atta", "Helon Habila", "Elnathan John"]),
    ("Who wrote 'The Handmaid's Tale'?", "Margaret Atwood", ["Ursula K. Le Guin", "Octavia Butler", "Doris Lessing"]),
    ("Who wrote 'Oryx and Crake'?", "Margaret Atwood", ["Ursula K. Le Guin", "Octavia Butler", "Kazuo Ishiguro"]),
    ("Who wrote 'The Remains of the Day'?", "Kazuo Ishiguro", ["Ian McEwan", "Julian Barnes", "Martin Amis"]),
    ("Who wrote 'Never Let Me Go'?", "Kazuo Ishiguro", ["Ian McEwan", "Jeanette Winterson", "A.S. Byatt"]),
    ("Who wrote 'Atonement'?", "Ian McEwan", ["Kazuo Ishiguro", "Julian Barnes", "Nick Hornby"]),
    ("Who wrote 'The Sense of an Ending'?", "Julian Barnes", ["Ian McEwan", "Kazuo Ishiguro", "Martin Amis"]),
    ("Who wrote 'White Noise'?", "Don DeLillo", ["Philip Roth", "John Updike", "Thomas Pynchon"]),
    ("Who wrote 'Underworld'?", "Don DeLillo", ["Philip Roth", "Saul Bellow", "Thomas Pynchon"]),
    ("Who wrote 'Gravity's Rainbow'?", "Thomas Pynchon", ["Don DeLillo", "John Barth", "William Gaddis"]),
    ("Who wrote 'Infinite Jest'?", "David Foster Wallace", ["Jonathan Franzen", "Dave Eggers", "Jeffrey Eugenides"]),
    ("Who wrote 'The Corrections'?", "Jonathan Franzen", ["David Foster Wallace", "Jeffrey Eugenides", "Dave Eggers"]),
    ("Who wrote 'The Virgin Suicides'?", "Jeffrey Eugenides", ["Jonathan Franzen", "Michael Chabon", "Nathan Englander"]),
    ("Who wrote 'Middlesex'?", "Jeffrey Eugenides", ["Jonathan Franzen", "Michael Chabon", "David Mitchell"]),
    ("Who wrote 'The Amazing Adventures of Kavalier and Clay'?", "Michael Chabon", ["Jeffrey Eugenides", "Jonathan Franzen", "Nathan Englander"]),
    ("Who wrote 'Freedom' (2010)?", "Jonathan Franzen", ["Jeffrey Eugenides", "David Foster Wallace", "Richard Franzen"]),
    ("Who wrote 'Blood Meridian'?", "Cormac McCarthy", ["Philip Roth", "Don DeLillo", "Thomas Pynchon"]),
    ("Who wrote 'No Country for Old Men'?", "Cormac McCarthy", ["Philip Roth", "Don DeLillo", "Denis Johnson"]),
    ("Who wrote 'The Road'?", "Cormac McCarthy", ["Philip Roth", "Don DeLillo", "John Updike"]),
    ("What Toni Morrison novel features the protagonist Milkman Dead searching for his roots?", "Song of Solomon", ["Sula", "The Bluest Eye", "Tar Baby"]),
    ("Who wrote 'Song of Solomon'?", "Toni Morrison", ["Alice Walker", "Gloria Naylor", "Maya Angelou"]),
    ("Who wrote 'Their Eyes Were Watching God'?", "Zora Neale Hurston", ["Toni Morrison", "Alice Walker", "Langston Hughes"]),
    ("Who wrote 'Invisible Man' (1952)?", "Ralph Ellison", ["Richard Wright", "James Baldwin", "Chester Himes"]),
    ("Who wrote 'Native Son'?", "Richard Wright", ["Ralph Ellison", "James Baldwin", "Chester Himes"]),
    ("Who wrote 'Giovanni's Room'?", "James Baldwin", ["Ralph Ellison", "Richard Wright", "Langston Hughes"]),
    ("Who wrote 'The Bell Jar'?", "Sylvia Plath", ["Anne Sexton", "Adrienne Rich", "Louise Glück"]),
    ("What is the pen name used by Sylvia Plath for 'The Bell Jar'?", "Victoria Lucas", ["S. Plath", "Margaret Peters", "Jean Rhys"]),
    ("Who wrote 'Wide Sargasso Sea'?", "Jean Rhys", ["Zadie Smith", "Andrea Levy", "Edwidge Danticat"]),
    ("What classic novel does 'Wide Sargasso Sea' serve as a prequel to?", "Jane Eyre", ["Wuthering Heights", "The Turn of the Screw", "Rebecca"]),
    ("Who wrote 'Mrs Dalloway'?", "Virginia Woolf", ["Katherine Mansfield", "Edith Wharton", "Gertrude Stein"]),
    ("Who wrote 'To the Lighthouse'?", "Virginia Woolf", ["Katherine Mansfield", "Dorothy Richardson", "May Sinclair"]),
    ("Who wrote 'Ulysses'?", "James Joyce", ["Samuel Beckett", "Flann O'Brien", "Brendan Behan"]),
    ("What city is 'Ulysses' set in?", "Dublin", ["London", "Paris", "New York"]),
    ("What single day does 'Ulysses' take place on?", "June 16, 1904 (Bloomsday)", ["June 21, 1900", "July 4, 1906", "April 1, 1904"]),
    ("Who wrote 'Waiting for Godot'?", "Samuel Beckett", ["Harold Pinter", "Tom Stoppard", "Eugene Ionesco"]),
    ("What genre is 'Waiting for Godot' associated with?", "Theatre of the Absurd", ["Realism", "Expressionism", "Naturalism"]),
    ("Who wrote 'In Search of Lost Time' (À la recherche du temps perdu)?", "Marcel Proust", ["Gustave Flaubert", "Émile Zola", "André Gide"]),
    ("Who wrote 'The Trial'?", "Franz Kafka", ["Albert Camus", "Jean-Paul Sartre", "Hermann Hesse"]),
    ("Who wrote 'The Metamorphosis'?", "Franz Kafka", ["Albert Camus", "Thomas Mann", "Hermann Hesse"]),
    ("What does Gregor Samsa transform into in 'The Metamorphosis'?", "A giant insect", ["A wolf", "A bird", "A fish"]),
    ("Who wrote 'The Stranger' (L'Étranger)?", "Albert Camus", ["Jean-Paul Sartre", "Simone de Beauvoir", "André Gide"]),
    ("Who wrote 'Nausea' (La Nausée)?", "Jean-Paul Sartre", ["Albert Camus", "Simone de Beauvoir", "André Malraux"]),
    ("Who wrote 'The Second Sex'?", "Simone de Beauvoir", ["Virginia Woolf", "Germaine Greer", "Betty Friedan"]),
    ("Who wrote 'Lolita'?", "Vladimir Nabokov", ["Philip Roth", "John Updike", "Saul Bellow"]),
    ("Who wrote 'Pale Fire'?", "Vladimir Nabokov", ["Philip Roth", "John Barth", "Thomas Pynchon"]),
    ("Who wrote 'The Age of Innocence'?", "Edith Wharton", ["Henry James", "Kate Chopin", "Willa Cather"]),
    ("Who wrote 'The Portrait of a Lady'?", "Henry James", ["Edith Wharton", "Willa Cather", "Theodore Dreiser"]),
    ("Who wrote 'Sister Carrie'?", "Theodore Dreiser", ["Upton Sinclair", "Frank Norris", "Edith Wharton"]),
    ("Who wrote 'The Jungle'?", "Upton Sinclair", ["Theodore Dreiser", "Jack London", "Frank Norris"]),
    ("Who wrote 'Death in Venice'?", "Thomas Mann", ["Stefan Zweig", "Hermann Hesse", "Robert Musil"]),
    ("Who wrote 'The Magic Mountain'?", "Thomas Mann", ["Hermann Hesse", "Robert Musil", "Stefan Zweig"]),
    ("Who wrote 'Siddhartha'?", "Hermann Hesse", ["Thomas Mann", "Franz Kafka", "Robert Musil"]),
    ("Who wrote 'If on a winter's night a traveler'?", "Italo Calvino", ["Umberto Eco", "Alberto Moravia", "Leonardo Sciascia"]),
    ("Who wrote 'The Name of the Rose'?", "Umberto Eco", ["Italo Calvino", "Leonardo Sciascia", "Primo Levi"]),
    ("Who wrote 'If This Is a Man' (Survival in Auschwitz)?", "Primo Levi", ["Elie Wiesel", "Viktor Frankl", "Jean Améry"]),
    ("Who wrote 'Night'?", "Elie Wiesel", ["Primo Levi", "Viktor Frankl", "Jean Améry"]),
    ("Who wrote 'Man's Search for Meaning'?", "Viktor Frankl", ["Elie Wiesel", "Primo Levi", "Immanuel Kant"]),
    ("Who wrote 'I Know Why the Caged Bird Sings'?", "Maya Angelou", ["Toni Morrison", "Alice Walker", "Zora Neale Hurston"]),
    ("Who wrote 'A Raisin in the Sun'?", "Lorraine Hansberry", ["Gwendolyn Brooks", "Nikki Giovanni", "Langston Hughes"]),
    ("Who wrote 'The House on Mango Street'?", "Sandra Cisneros", ["Isabel Allende", "Julia Alvarez", "Ana Castillo"]),
    ("Who wrote 'Love in the Time of Cholera'?", "Gabriel García Márquez", ["Mario Vargas Llosa", "Isabel Allende", "Jorge Amado"]),
    ("Who wrote 'The House of the Spirits'?", "Isabel Allende", ["Gabriel García Márquez", "Mario Vargas Llosa", "Laura Esquivel"]),
    ("Who wrote 'Like Water for Chocolate'?", "Laura Esquivel", ["Isabel Allende", "Sandra Cisneros", "Julia Alvarez"]),
    ("Who wrote 'The Alchemist'?", "Paulo Coelho", ["Isabel Allende", "Gabriel García Márquez", "Jorge Amado"]),
    ("Who wrote 'Norwegian Wood'?", "Haruki Murakami", ["Yasunari Kawabata", "Kenzaburo Oe", "Mishima Yukio"]),
    ("Who wrote 'Kafka on the Shore'?", "Haruki Murakami", ["Yasunari Kawabata", "Kenzaburo Oe", "Ryu Murakami"]),
    ("Who wrote 'Snow Country'?", "Yasunari Kawabata", ["Mishima Yukio", "Haruki Murakami", "Junichiro Tanizaki"]),
    ("Who wrote 'The Woman in the Dunes'?", "Kobo Abe", ["Yasunari Kawabata", "Kenzaburo Oe", "Mishima Yukio"]),
    ("Who wrote 'The Wind-Up Bird Chronicle'?", "Haruki Murakami", ["Kenzaburo Oe", "Yasunari Kawabata", "Ryu Murakami"]),
    ("Who wrote 'Q&A' (the novel that became 'Slumdog Millionaire')?", "Vikas Swarup", ["Salman Rushdie", "Aravind Adiga", "Arundhati Roy"]),
    ("Who wrote 'The White Tiger'?", "Aravind Adiga", ["Salman Rushdie", "Vikas Swarup", "Vikram Seth"]),
    ("Who wrote 'A Fine Balance'?", "Rohinton Mistry", ["Salman Rushdie", "Vikram Seth", "Amitav Ghosh"]),
    ("What Salman Rushdie novel is set in Pakistan and explores the theme of shame?", "Shame", ["Midnight's Children", "The Moor's Last Sigh", "East, West"]),
    ("Who wrote 'White Teeth' (2000)?", "Zadie Smith", ["Monica Ali", "Andrea Levy", "Hari Kunzru"]),
    ("Who wrote 'Small Island'?", "Andrea Levy", ["Zadie Smith", "Monica Ali", "Bernardine Evaristo"]),
    ("Who wrote 'Brick Lane'?", "Monica Ali", ["Zadie Smith", "Andrea Levy", "Hari Kunzru"]),
    ("Who wrote 'NW' and 'On Beauty'?", "Zadie Smith", ["Monica Ali", "Bernardine Evaristo", "Andrea Levy"]),
    ("Who won the Booker Prize in 2019 jointly for 'Girl, Woman, Other'?", "Bernardine Evaristo", ["Zadie Smith", "Andrea Levy", "Monica Ali"]),
    ("What Margaret Atwood novel also won the Booker Prize jointly in 2019?", "The Testaments", ["The Handmaid's Tale", "Alias Grace", "Oryx and Crake"]),
    ("Who wrote 'Lincoln in the Bardo'?", "George Saunders", ["Joshua Ferris", "Adam Johnson", "Nathan Englander"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is the term for a novel that follows the moral and psychological development of a young protagonist?", "Bildungsroman", ["Künstlerroman", "Epistolary novel", "Roman à clef"]),
    ("What is a 'roman à clef'?", "A novel about real people with fictionalised names", ["A French crime novel", "A novel told in letters", "A novel with an unreliable narrator"]),
    ("What is an 'epistolary novel'?", "A novel told through letters or documents", ["A novel without a plot", "A novel told in verse", "A novel about ancient history"]),
    ("What is 'stream of consciousness' as a literary technique?", "Narrative that directly represents a character's continuous flow of thoughts", ["A plot told in reverse order", "A story told by multiple narrators", "A poem mimicking flowing water"]),
    ("Which author is most associated with pioneering stream-of-consciousness technique?", "Virginia Woolf", ["James Joyce", "Dorothy Richardson", "William Faulkner"]),
    ("What is metafiction?", "Fiction that self-consciously draws attention to its own status as a fictional artefact", ["Fiction set inside other books", "Non-fiction presented as fiction", "Fiction about writing"]),
    ("Who coined the term 'magical realism' in relation to Latin American literature?", "Angel Flores", ["Gabriel García Márquez", "Alejo Carpentier", "Günter Grass"]),
    ("What literary movement featured writers like Jack Kerouac, Allen Ginsberg, and William S. Burroughs?", "Beat Generation", ["Harlem Renaissance", "Lost Generation", "New York School"]),
    ("Who wrote 'On the Road'?", "Jack Kerouac", ["Allen Ginsberg", "William S. Burroughs", "Lawrence Ferlinghetti"]),
    ("Who wrote 'Howl' (1956), the defining poem of the Beat Generation?", "Allen Ginsberg", ["Jack Kerouac", "Lawrence Ferlinghetti", "Gregory Corso"]),
    ("What is the 'Lost Generation' in literature?", "American writers who came of age during World War I, like Hemingway and Fitzgerald", ["British writers who died in WWI", "Writers who rejected all traditions after WWII", "African-American writers of the Harlem Renaissance"]),
    ("What is the Harlem Renaissance?", "A cultural, social and artistic explosion among African Americans in the 1920s-30s", ["A movement of Black artists in the 1960s", "A Latin American literary boom", "A French artistic movement"]),
    ("Who is considered the father of African-American literature?", "Frederick Douglass", ["Langston Hughes", "Zora Neale Hurston", "W.E.B. Du Bois"]),
    ("What is the 'Latin American Boom'?", "A literary movement of the 1960s-70s featuring Márquez, Vargas Llosa, Cortázar and Fuentes", ["A surge in Spanish-language publishers", "A movement of translations into English", "A political literary trend in Chile"]),
    ("What is an 'unreliable narrator'?", "A narrator whose credibility is compromised", ["A narrator who tells events out of order", "A narrator who is not human", "A narrator who changes throughout the story"]),
    ("What is 'intertextuality' in literature?", "The way texts draw upon and refer to other texts", ["The space between chapters", "The relationship between an author and publisher", "The literal meaning of a text"]),
    ("What is the term for a story within a story?", "Frame narrative", ["Mise en abyme", "Metafiction", "Embedded narrative"]),
    ("Who wrote 'Don Quixote', often called the first modern European novel?", "Miguel de Cervantes", ["Lope de Vega", "Francisco de Quevedo", "Tirso de Molina"]),
    ("What is the first novel in English often cited by scholars?", "Robinson Crusoe", ["Pamela", "Tom Jones", "Moll Flanders"]),
    ("Who wrote 'Pamela, or Virtue Rewarded' (1740), one of the earliest English novels?", "Samuel Richardson", ["Henry Fielding", "Daniel Defoe", "Laurence Sterne"]),
    ("Who wrote 'Tristram Shandy', famous for its playful, digressive structure?", "Laurence Sterne", ["Henry Fielding", "Samuel Richardson", "Oliver Goldsmith"]),
    ("What Geoffrey Chaucer work features pilgrims telling stories on their way to Canterbury?", "The Canterbury Tales", ["Troilus and Criseyde", "The Parliament of Fowls", "The Book of the Duchess"]),
    ("In what century did Geoffrey Chaucer write?", "14th century", ["13th century", "15th century", "12th century"]),
    ("What is 'allegory' in literature?", "A story where characters and events represent abstract ideas or moral qualities", ["A story told from multiple perspectives", "A very short story with a twist", "A story set in the future"]),
    ("What Edmund Spenser epic poem uses allegory to explore virtues?", "The Faerie Queene", ["Paradise Lost", "The Prelude", "The Rape of the Lock"]),
    ("Who wrote 'Paradise Lost'?", "John Milton", ["Edmund Spenser", "John Donne", "Andrew Marvell"]),
    ("Who wrote 'Pilgrim's Progress'?", "John Bunyan", ["John Milton", "John Donne", "George Herbert"]),
    ("What is a 'picaresque' novel?", "A novel following a roguish hero's episodic adventures in a corrupt society", ["A novel set in a picturesque landscape", "A novel told in pictures", "A novel about pirates"]),
    ("Who wrote 'The Canterbury Tales' and in what language?", "Geoffrey Chaucer, in Middle English", ["John Gower, in Middle English", "William Langland, in Anglo-Saxon", "The Pearl Poet, in Latin"]),
    ("What is 'naturalism' in literary terms?", "A style applying scientific determinism to fiction, showing how environment shapes character", ["Nature writing about the outdoors", "A style using natural, unadorned language", "Poetry inspired by the natural world"]),
    ("Who wrote 'Sister Carrie' and is associated with literary naturalism?", "Theodore Dreiser", ["Frank Norris", "Stephen Crane", "Hamlin Garland"]),
    ("What Stephen Crane novel features Henry Fleming in the Civil War?", "The Red Badge of Courage", ["Maggie: A Girl of the Streets", "Active Service", "George's Mother"]),
    ("What is a 'Künstlerroman'?", "A novel about the development of an artist", ["A German word for crime novel", "A novel about military campaigns", "A novel told in poetry"]),
    ("James Joyce's 'A Portrait of the Artist as a Young Man' is an example of which novel type?", "Künstlerroman and Bildungsroman", ["Roman à clef", "Picaresque", "Gothic novel"]),
    ("What is the 'gothic novel' in literary history?", "A genre of fiction combining horror, the supernatural, and romance, originating in 18th-century England", ["A novel written in Gothic script", "German Romantic fiction", "A novel about medieval history"]),
    ("What is considered the first Gothic novel?", "The Castle of Otranto by Horace Walpole", ["Frankenstein by Mary Shelley", "Dracula by Bram Stoker", "The Mysteries of Udolpho by Ann Radcliffe"]),
    ("What is 'magical realism' defined as?", "Fiction that presents magical elements as a normal part of reality", ["Fiction about magicians", "Science fiction set on another planet", "Fantasy with a magic system"]),
    ("What is the 'Booker International Prize'?", "A prize for the best fiction translated into English", ["The Booker Prize for non-English authors", "A prize for debut novels", "A prize for crime fiction"]),
    ("Who was the first winner of the Pulitzer Prize for Fiction (then Novel) in 1918?", "Ernest Poole (His Family)", ["Booth Tarkington", "Willa Cather", "Theodore Dreiser"]),
    ("What Toni Morrison novel won the Pulitzer Prize for Fiction in 1988?", "Beloved", ["Song of Solomon", "Sula", "The Bluest Eye"]),
    ("What was the original title of Jane Austen's 'Pride and Prejudice' during drafting?", "First Impressions", ["Sense and Sensibility", "Second Chances", "Elinor and Marianne"]),
    ("What Austen novel features the character Mr. Darcy?", "Pride and Prejudice", ["Persuasion", "Emma", "Sense and Sensibility"]),
    ("What is the concept of 'free indirect discourse'?", "A technique blending third-person narration with a character's inner thoughts without quotation marks", ["The right of an author to express views freely", "Narration in the second person", "Dialogue without attribution"]),
    ("Which novel begins: 'Call me Ishmael'?", "Moby-Dick", ["Billy Budd", "Typee", "The Confidence-Man"]),
    ("Which novel begins: 'It was the best of times, it was the worst of times'?", "A Tale of Two Cities", ["Great Expectations", "Bleak House", "Our Mutual Friend"]),
    ("Which novel begins: 'It is a truth universally acknowledged'?", "Pride and Prejudice", ["Sense and Sensibility", "Emma", "Persuasion"]),
    ("Which novel begins: 'All happy families are alike'?", "Anna Karenina", ["War and Peace", "The Brothers Karamazov", "Crime and Punishment"]),
    ("Who wrote 'Anna Karenina'?", "Leo Tolstoy", ["Fyodor Dostoevsky", "Ivan Turgenev", "Nikolai Gogol"]),
    ("Which novel begins: 'Last night I dreamt I went to Manderley again'?", "Rebecca", ["Jamaica Inn", "My Cousin Rachel", "The House on the Strand"]),
    ("Who wrote 'Rebecca' (1938)?", "Daphne du Maurier", ["Agatha Christie", "Dorothy L. Sayers", "Mary Stewart"]),
    ("What is 'pastiche' in literature?", "A work that imitates the style of another author or work", ["A work that plagiarises", "An unfinished manuscript", "A work published posthumously"]),
    ("Who wrote 'The Good Soldier' (1915), often called the finest French novel in the English language?", "Ford Madox Ford", ["Joseph Conrad", "Henry James", "D.H. Lawrence"]),
    ("Who wrote 'Heart of Darkness'?", "Joseph Conrad", ["Rudyard Kipling", "H.G. Wells", "Thomas Hardy"]),
    ("What literary device involves a reference to another literary work or famous figure?", "Allusion", ["Allegory", "Simile", "Metaphor"]),
    ("What is 'anachronism' in literary analysis?", "Something placed in the wrong historical time period", ["A character who narrates from the future", "A story told in reverse", "A poem with no clear time setting"]),
    ("What is the 'pathetic fallacy'?", "The attribution of human emotions to nature", ["Excessive sentimentality in fiction", "A character feeling sympathy for the villain", "A story with a sad ending"]),
    ("Who coined the term 'pathetic fallacy'?", "John Ruskin", ["I.A. Richards", "T.S. Eliot", "F.R. Leavis"]),
    ("What T.S. Eliot poem contains the lines 'April is the cruellest month'?", "The Waste Land", ["The Love Song of J. Alfred Prufrock", "Four Quartets", "Ash Wednesday"]),
    ("Who wrote 'Four Quartets'?", "T.S. Eliot", ["W.B. Yeats", "Ezra Pound", "W.H. Auden"]),
    ("Who wrote 'The Second Coming' poem?", "W.B. Yeats", ["T.S. Eliot", "Wilfred Owen", "Siegfried Sassoon"]),
    ("Who wrote 'Dulce et Decorum Est'?", "Wilfred Owen", ["Siegfried Sassoon", "Rupert Brooke", "Edward Thomas"]),
    ("What is 'sprung rhythm' in poetry?", "A rhythmic system invented by Gerard Manley Hopkins counting only stressed syllables", ["Verse with completely irregular rhythm", "A Japanese poetic form", "Verse that springs from one topic to another"]),
    ("Who invented 'sprung rhythm'?", "Gerard Manley Hopkins", ["Walt Whitman", "Emily Dickinson", "Alfred Lord Tennyson"]),
    ("What is a 'villanelle'?", "A 19-line poem with two repeating rhymes and two refrains", ["A 14-line sonnet variant", "A 12-line ode", "An unrhymed 8-line poem"]),
    ("What Dylan Thomas poem is a well-known villanelle?", "Do Not Go Gentle into That Good Night", ["Fern Hill", "And Death Shall Have No Dominion", "The Force That Through the Green Fuse"]),
    ("What is 'in medias res'?", "Starting a narrative in the middle of the action", ["Ending without resolution", "Using internal monologue", "Writing in the second person"]),
    ("What is the 'deus ex machina' in literature?", "An unexpected power or event that saves a seemingly hopeless situation", ["A god who appears as a character", "A sudden plot reversal", "A hidden villain revealed at the end"]),
    ("What is 'dramatic irony'?", "When the audience knows something a character does not", ["When a character says the opposite of what they mean", "When a plot twist reverses expectations", "When a character acts against their interest"]),
    ("What is 'catharsis' in Aristotle's theory of tragedy?", "The emotional purging or release felt by the audience at the end of a tragedy", ["The moral lesson of a story", "The climax of a plot", "The villain's defeat"]),
    ("Who wrote 'Poetics', the foundational work of literary theory?", "Aristotle", ["Plato", "Socrates", "Homer"]),
    ("What is the 'hero's journey' also known as?", "The monomyth", ["The protagonist arc", "The story circle", "The narrative helix"]),
    ("Who formulated the concept of the monomyth?", "Joseph Campbell", ["Carl Jung", "Northrop Frye", "Vladimir Propp"]),
    ("What is a 'folio'?", "A book size made by folding a large sheet of paper once", ["A collection of poems", "A manuscript in Gothic script", "A first edition of any book"]),
    ("What are the Shakespeare First Folio plays?", "The first collected edition of Shakespeare's plays, published in 1623", ["The first quarto editions", "Shakespeare's personal notebooks", "Plays attributed to Shakespeare but possibly by others"]),
    ("Who are the 'Inklings'?", "A literary group including C.S. Lewis, J.R.R. Tolkien, and Charles Williams", ["Beat Generation writers", "Bloomsbury Group members", "Lost Generation writers"]),
    ("What is the 'Bloomsbury Group'?", "An intellectual group of English writers and artists including Virginia Woolf and E.M. Forster", ["A publishing company", "A group of Victorian novelists", "A poetry movement in the 1950s"]),
    ("Who wrote 'A Passage to India'?", "E.M. Forster", ["Rudyard Kipling", "Virginia Woolf", "D.H. Lawrence"]),
    ("Who wrote 'Howards End'?", "E.M. Forster", ["Virginia Woolf", "D.H. Lawrence", "Arnold Bennett"]),
    ("Who wrote 'Sons and Lovers'?", "D.H. Lawrence", ["Thomas Hardy", "Arnold Bennett", "John Galsworthy"]),
    ("Who wrote 'Far from the Madding Crowd'?", "Thomas Hardy", ["George Eliot", "Anthony Trollope", "William Makepeace Thackeray"]),
    ("Who wrote 'Tess of the d'Urbervilles'?", "Thomas Hardy", ["George Eliot", "Anthony Trollope", "Charles Dickens"]),
    ("What is the 'nouveau roman' (new novel) in French literature?", "A 1950s-60s French literary movement rejecting traditional narrative and character", ["A movement of newly translated novels", "A genre of French crime fiction", "A French school of poetry"]),
    ("Who is associated with the 'nouveau roman' movement in France?", "Alain Robbe-Grillet", ["Albert Camus", "Jean-Paul Sartre", "André Gide"]),
    ("What is the 'Oulipo' literary group known for?", "Writing under strict formal constraints, like composing without using a particular letter", ["Satirical political writing", "Stream-of-consciousness novels", "Magic realist fiction"]),
    ("Who wrote 'A Void' (La Disparition), a novel written entirely without the letter 'e'?", "Georges Perec", ["Raymond Queneau", "Italo Calvino", "Boris Vian"]),
    ("What is a 'palimpsest' in literary theory?", "A text that bears the traces of earlier writing or has been revised or overwritten", ["A manuscript on parchment", "A plagiarised text", "A text with multiple endings"]),
    ("What famous autobiography begins 'I am an invisible man'?", "Invisible Man by Ralph Ellison", ["Narrative of the Life of Frederick Douglass", "Black Boy by Richard Wright", "I Know Why the Caged Bird Sings"]),
    ("What is 'ekphrasis' in literature?", "A vivid written description of a work of visual art", ["A poem about death", "A speech within a speech", "A list of names in verse"]),
    ("What is 'anagnorisis' in Aristotle's theory of tragedy?", "The moment of critical discovery or recognition by the protagonist", ["The tragic flaw of the hero", "The emotional climax of the play", "The final resolution of the plot"]),
    ("What is 'hamartia' in tragedy?", "The fatal flaw or error of a tragic hero", ["The moment of recognition", "The final reversal of fortune", "The chorus's commentary"]),
    ("What is 'peripeteia' in tragedy?", "A sudden reversal of fortune for the protagonist", ["The tragic flaw", "The moment of recognition", "The prologue spoken by the chorus"]),
    ("What is a 'kenning' in Old English poetry?", "A compound expression replacing a simple noun (e.g., 'whale-road' for sea)", ["A type of rhyme scheme", "A repeated refrain", "A form of alliteration"]),
    ("What is the oldest surviving Old English epic poem?", "Beowulf", ["The Battle of Maldon", "The Wanderer", "The Seafarer"]),
    ("In what century was 'Beowulf' likely composed?", "8th century", ["5th century", "12th century", "11th century"]),
    ("What is a 'sestina'?", "A 39-line poem with six repeating end-words", ["A 14-line Italian sonnet", "A 5-line limerick", "A 17-syllable Japanese form"]),
    ("Who wrote 'The Faerie Queene'?", "Edmund Spenser", ["Philip Sidney", "Christopher Marlowe", "John Milton"]),
    ("What is 'negative capability', as defined by John Keats?", "The ability to remain in uncertainty without irritably reaching after fact and reason", ["The capacity to write about suffering", "The skill of revising one's own work", "The power of a poem to depress the reader"]),
    ("What is 'objective correlative', as coined by T.S. Eliot?", "A set of objects or events that evoke a particular emotion in the reader", ["An image that contradicts the poem's theme", "A symbol shared between two texts", "An allusion to a historical event"]),
    ("What French theorist declared the 'Death of the Author'?", "Roland Barthes", ["Michel Foucault", "Jacques Derrida", "Julia Kristeva"]),
    ("What is Jacques Derrida's concept of 'différance'?", "The idea that meaning in language is always deferred and differs from itself", ["The gap between author and reader", "The difference between fiction and non-fiction", "A French grammar rule"]),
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
                "hint": f"{level.capitalize()} books question - think carefully.",
                "active": True,
                "createdBy": "seed_books_quizzes.py",
                "updatedAt": firestore.SERVER_TIMESTAMP,
            })
    return out


def main() -> None:
    parser = argparse.ArgumentParser(description="Seed books trivia into Firestore.")
    parser.add_argument("--service", default="service.json")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--wipe", action="store_true", help="Delete existing books Questions first")
    args = parser.parse_args()

    questions = make_questions()
    dist = {0: 0, 1: 0, 2: 0, 3: 0}
    for q in questions:
        dist[q["correctIndex"]] += 1
    print(f"Prepared {len(questions)} books questions.")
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
        print(f"Wiped {deleted} existing books questions.")

    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(questions_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} books questions to Categories/{CATEGORY_ID}/Questions.")


if __name__ == "__main__":
    main()
