#!/usr/bin/env python3
"""Seed 300 TECHNOLOGY trivia questions into Firestore."""

from __future__ import annotations
import argparse, random, re
from typing import List, Tuple
import firebase_admin
from firebase_admin import credentials, firestore

CATEGORY_ID = "technology"
CATEGORY_NAME = "Technology"
SHUFFLE_SEED = 20250101

EASY: List[Tuple[str, str, List[str]]] = [
    ("Who co-founded Apple Inc. and is most associated with its success?", "Steve Jobs", ["Bill Gates", "Jeff Bezos", "Elon Musk"]),
    ("What does CPU stand for?", "Central Processing Unit", ["Core Processing Unit", "Computer Power Unit", "Central Program Utility"]),
    ("What does HTML stand for?", "HyperText Markup Language", ["High Transfer Markup Language", "HyperText Machine Language", "Hyper Transfer Markup Logic"]),
    ("What year was the iPhone first released?", "2007", ["2005", "2009", "2010"]),
    ("What company makes the Android operating system?", "Google", ["Apple", "Microsoft", "Samsung"]),
    ("What does GPS stand for?", "Global Positioning System", ["Ground Positioning System", "General Positioning Software", "Global Proxy System"]),
    ("What does USB stand for?", "Universal Serial Bus", ["Universal System Bus", "Unified Serial Bus", "Universal Software Bridge"]),
    ("What does Wi-Fi allow devices to do?", "Connect to the internet wirelessly", ["Charge batteries wirelessly", "Print wirelessly only", "Share files via Bluetooth"]),
    ("What social media platform is known for short posts with a character limit?", "Twitter (now X)", ["Instagram", "TikTok", "Pinterest"]),
    ("What does 'AI' stand for?", "Artificial Intelligence", ["Automated Interface", "Advanced Internet", "Algorithmic Input"]),
    ("What does 'URL' stand for?", "Uniform Resource Locator", ["Universal Resource Link", "Uniform Reference Location", "User Resource Locator"]),
    ("What does 'RAM' stand for?", "Random Access Memory", ["Read-All Memory", "Runtime Access Module", "Remote Access Module"]),
    ("What does 'PC' stand for in computing?", "Personal Computer", ["Portable Computer", "Processing Core", "Program Controller"]),
    ("Who co-founded Microsoft?", "Bill Gates and Paul Allen", ["Steve Jobs and Steve Wozniak", "Jeff Bezos and Andy Jassy", "Larry Page and Sergey Brin"]),
    ("Who founded Amazon?", "Jeff Bezos", ["Elon Musk", "Bill Gates", "Mark Zuckerberg"]),
    ("Who founded Facebook?", "Mark Zuckerberg", ["Jack Dorsey", "Jeff Bezos", "Larry Page"]),
    ("Who invented the World Wide Web?", "Tim Berners-Lee", ["Bill Gates", "Steve Jobs", "Vint Cerf"]),
    ("What does 'www' stand for?", "World Wide Web", ["World Wide Wire", "Wide Web World", "World Wire Web"]),
    ("What does 'PDF' stand for?", "Portable Document Format", ["Printable Document File", "Personal Data Format", "Portable Data File"]),
    ("What does 'OS' stand for in computing?", "Operating System", ["Output Software", "Online Server", "Open Source"]),
    ("What is Windows?", "Microsoft's operating system", ["Apple's operating system", "Google's operating system", "IBM's operating system"]),
    ("What is a 'byte'?", "A unit of digital information equal to 8 bits", ["A unit equal to 10 bits", "A unit equal to 16 bits", "A unit equal to 4 bits"]),
    ("What does 'HTTP' stand for?", "HyperText Transfer Protocol", ["High Transfer Text Protocol", "HyperText Transmission Process", "Hyper Transfer Technology Protocol"]),
    ("What is a computer 'virus'?", "Malicious software that replicates and spreads to other systems", ["A hardware fault caused by overheating", "A software bug introduced accidentally", "A network connectivity error"]),
    ("What is 'streaming'?", "Delivering media content over the internet in real time", ["Downloading content before playing it", "Recording video for later playback", "Connecting a phone to a TV"]),
    ("What company owns YouTube?", "Google", ["Meta", "Microsoft", "Amazon"]),
    ("What does 'GIF' stand for?", "Graphics Interchange Format", ["General Image Format", "Graphics Image File", "General Interchange Format"]),
    ("What is a 'server'?", "A computer that provides data or services to other computers over a network", ["A program that scans for viruses", "A backup hard drive", "A type of internet browser"]),
    ("What does 'Wi-Fi' stand for?", "Wireless Fidelity", ["Wide Frequency", "Wireless Framework", "Web Interface"]),
    ("What is 'spam' in email?", "Unsolicited mass email messages", ["Encrypted private messages", "Important newsletters", "Forwarded chain emails"]),
    ("What is a 'firewall' in computing?", "Software or hardware that monitors network traffic for security", ["A heat management system in servers", "A backup power system", "An antivirus scan scheduler"]),
    ("What is 'the cloud' in technology?", "Remote servers accessed over the internet for storing and processing data", ["A storage device built into your phone", "A type of Wi-Fi signal", "An offline backup on your computer"]),
    ("What is Instagram?", "A photo and video sharing social media platform", ["A professional networking platform", "A cloud storage service", "A short-form video platform"]),
    ("What is TikTok?", "A short-form video sharing social media platform", ["A professional networking site", "An image-only social platform", "A music streaming service"]),
    ("What is WhatsApp?", "A messaging application owned by Meta", ["A video calling app by Google", "A Microsoft productivity tool", "A social network by Amazon"]),
    ("What does 'Ctrl+Z' do on most computers?", "Undo the last action", ["Redo the last action", "Copy selected text", "Zoom in on the screen"]),
    ("What does 'Ctrl+C' do on most computers?", "Copy selected content", ["Cut selected content", "Close the current window", "Save the current file"]),
    ("What does 'Ctrl+V' do on most computers?", "Paste copied content", ["Copy selected content", "Save the file", "Select all content"]),
    ("What is a 'laptop'?", "A portable personal computer", ["A desktop computer without a monitor", "A type of tablet with a stylus", "A handheld gaming device"]),
    ("What is a 'touchscreen'?", "A display that detects touch input directly on its surface",["A screen with extra brightness","A monitor connected by wireless","A projector-based display"],),
    ("What does 'SMS' stand for?", "Short Message Service", ["Simple Messaging System", "Standard Mobile Service", "Smartphone Messaging Standard"]),
    ("What is an 'emoji'?", "A digital icon or symbol expressing emotions in digital communication", ["A type of encrypted message", "An animated image file", "A social media filter"]),
    ("What is a 'QR code'?", "A matrix barcode readable by a smartphone camera", ["A Quick Response radio frequency tag", "A type of digital signature", "A barcode readable only by scanners"]),
    ("What is 'virtual reality' (VR)?", "A computer-generated immersive simulation of a three-dimensional environment", ["A TV streaming technology", "An augmented display on your phone screen", "A type of online multiplayer game"]),
    ("What is a 'drone'?", "An unmanned aerial vehicle controlled remotely or autonomously", ["A type of satellite antenna", "A high-speed internet device", "A ground-based delivery robot"]),
    ("What company makes the iPhone?", "Apple", ["Samsung", "Google", "Sony"]),
    ("What is 'Siri'?", "Apple's voice-activated personal assistant", ["Google's voice assistant", "Amazon's voice assistant", "Microsoft's voice assistant"]),
    ("What is 'Alexa'?", "Amazon's voice-activated personal assistant", ["Apple's voice assistant", "Google's voice assistant", "Samsung's voice assistant"]),
    ("What is a 'social network'?", "An online platform for connecting with others and sharing content", ["A corporate computer network", "A local area network for offices", "A government internet monitoring system"]),
    ("What year was Twitter (now X) founded?", "2006", ["2004", "2008", "2010"]),
    ("What year was Facebook founded?", "2004", ["2001", "2006", "2008"]),
    ("What year was YouTube founded?", "2005", ["2003", "2007", "2009"]),
    ("What is a 'podcast'?", "A series of digital audio episodes available for streaming or download", ["A live radio broadcast online", "A video series on YouTube", "A music streaming playlist"]),
    ("What does 'LED' stand for?", "Light Emitting Diode", ["Light Energy Device", "Laser Emission Display", "Low Energy Display"]),
    ("What is a 'microchip'?", "A tiny semiconductor device containing electronic circuits", ["A small wireless transmitter", "A type of computer memory stick", "A mini solar panel"]),
    ("What company makes PlayStation?", "Sony", ["Microsoft", "Nintendo", "Sega"]),
    ("What is a 'screenshot'?", "A captured image of what is displayed on a screen", ["A photo taken with a phone camera", "A scan of a printed document", "A video recording of the screen"]),
    ("What is a 'router'?", "A networking device that forwards data packets between computer networks", ["A device that stores internet passwords", "A wireless speaker hub", "A type of computer processor"]),
    ("What is a 'SIM card'?", "A smart card in a mobile phone storing subscriber identity information", ["A backup battery for smartphones", "A type of memory card for photos", "A wireless chip for Wi-Fi"]),
    ("What is 'augmented reality' (AR)?", "Technology that overlays digital information on the real world", ["A fully computer-generated environment", "A high-resolution display technology", "A 3D printing technique"]),
    ("What is 'Spotify'?", "A music streaming service", ["A podcast creation platform", "A video streaming service", "A digital radio station"]),
    ("What is 'Google Maps'?", "A web-based mapping and navigation service by Google", ["A satellite imaging service by NASA", "A GPS hardware company", "A travel booking website"]),
    ("What is 'artificial intelligence'?", "Computer systems performing tasks that typically require human intelligence", ["Software that can connect to the internet", "Programs that run very fast on modern hardware", "Any software that learns from user preferences"]),
    ("What was the first popular social network (early 2000s)?", "MySpace", ["Facebook", "Friendster", "Bebo"]),
    ("What is 'autocorrect'?", "A feature that automatically fixes typing mistakes", ["A grammar checker for email", "A spell checker in word processors only", "A feature that translates text"]),
    ("What is a 'notification'?", "An alert from an app or device about new information", ["A system update message only", "An email from a website", "A pop-up advertisement"]),
    ("What is 'face recognition' technology?", "Technology that identifies people by analysing facial features", ["A security camera system", "A filter that applies makeup in selfies", "A photo organisation tool"]),
    ("What does 'MP' stand for in camera specifications?", "Megapixels", ["Megaphotons", "Multi-pixel", "Micro-pixels"]),
    ("What is 'open source' software?", "Software whose source code is freely available for anyone to view, use, and modify", ["Software available for free download only", "Software without copyright protection", "Software made by volunteers only"]),
    ("What is 'Zoom'?", "A video conferencing application", ["A photo editing app", "A social media platform", "A file storage service"]),
    ("What does 'HD' mean in video?", "High Definition — higher resolution than standard definition", ["Hard Drive — referring to storage", "Hyper Display — an OLED screen type", "High Density — a disc format"]),
    ("What is a 'hashtag'?", "A word or phrase preceded by # used to tag content on social media", ["A type of internet security protocol", "A web address shortener", "A coded message in encrypted chats"]),
    ("What is 'machine learning'?", "A subset of AI where systems learn from data without being explicitly programmed", ["A robot that assembles itself", "Software that copies human typing", "A type of computer manufacturing"]),
    ("What is a 'download'?", "Receiving data from a remote server to your device", ["Sending data from your device to a server", "Compressing a file for storage", "Converting a video to audio"]),
    ("What is an 'upload'?", "Sending data from your device to a remote server", ["Receiving data from a server", "Backing up data to an external drive", "Converting a file format"]),
    ("What is the NES?", "The Nintendo Entertainment System — Nintendo's iconic home game console from 1983/1985", ["Nintendo's handheld console", "Sega's first game console", "Atari's flagship console"]),
    ("What does '4K' refer to in video?", "A resolution of approximately 4,000 horizontal pixels", ["Four thousand kilobytes of storage", "A frame rate of 4,000 fps", "A colour depth of 4,000 shades"]),
    ("What is 'copy and paste'?", "Duplicating selected content and placing it elsewhere", ["Moving a file from one folder to another", "Converting text to an image", "Archiving old files"]),
    ("What is a 'modem'?", "A device that connects computers to the internet via a telephone or cable line", ["A device that amplifies Wi-Fi signal", "A router that assigns IP addresses", "A USB hub for peripherals"]),
    ("What is a 'password'?", "A secret string of characters used to authenticate access to a system", ["A type of encryption key", "A network security certificate", "A device ID number"]),
    ("What is '3D printing'?", "Creating three-dimensional objects by layering material based on a digital model", ["Printing on both sides of paper simultaneously", "A high-resolution printing technique", "A holographic display system"]),
    ("What is a 'tablet' in computing?", "A portable touchscreen device larger than a smartphone", ["A compact laptop without a keyboard", "A type of digital pen", "A portable monitor"]),
    ("What is 'Bluetooth'?", "A wireless technology for short-range data exchange between devices", ["A long-range Wi-Fi standard", "A type of internet cable", "An NFC chip type"]),
    ("What is a 'pixel'?", "The smallest unit of a digital image or display", ["A type of display resolution standard", "A colour measurement unit", "A screen brightness unit"]),
    ("What does 'MP3' refer to?", "A widely used compressed audio file format", ["A video file format", "A 3-megapixel camera specification", "A type of USB connector"]),
    ("What is 'cybersecurity' in simple terms?", "Protecting computer systems and networks from attacks and unauthorised access", ["Testing software for bugs", "Managing cloud storage securely", "Monitoring employee internet use"]),
    ("What is a 'selfie'?", "A self-portrait photograph taken with a front-facing camera", ["A photo shared only with close friends", "A photo taken using a timer", "A portrait taken in a photo studio"]),
    ("What is 'Netflix'?", "A streaming service for films and TV shows on-demand", ["A TV broadcast network", "An online cinema ticketing service", "A video game subscription service"]),
    ("What is 'email'?", "Electronic mail sent and received over the internet", ["Encrypted messages sent via SMS", "A digital fax service", "A postal tracking system"]),
    ("What does 'HTTPS' indicate in a web address?", "A secure, encrypted connection to the website", ["A high-speed server connection", "A hosted website (not personal)", "A premium website subscription"]),
    ("What is a 'browser'?", "Software for accessing and navigating websites on the internet", ["A file management application", "An email client", "A software for editing documents"]),
    ("What company created the Chrome browser?", "Google", ["Apple", "Microsoft", "Mozilla"]),
    ("What is Zoom used for?", "Video conferencing and online meetings", ["Cloud storage", "Social networking", "Photo editing"]),
]

MEDIUM: List[Tuple[str, str, List[str]]] = [
    ("What was ARPANET?", "The US Defense Department's 1969 network that became the precursor to the internet", ["The first commercial internet provider", "A Soviet military communications network", "The first transatlantic telephone cable"]),
    ("Who invented the telephone?", "Alexander Graham Bell", ["Thomas Edison", "Nikola Tesla", "Guglielmo Marconi"]),
    ("What is Moore's Law?", "The observation that transistor density on integrated circuits doubles roughly every two years", ["A rule that computing costs halve every 18 months", "A law governing internet traffic growth", "A rule about data storage doubling"]),
    ("Who was Alan Turing?", "A British mathematician who pioneered computer science and cracked the Enigma code in WWII", ["The inventor of the transistor", "The founder of IBM", "The creator of the C programming language"]),
    ("What was the Turing Test?", "A test where a machine must exhibit intelligent behaviour indistinguishable from a human", ["A benchmark for processing speed", "A test for programming language efficiency", "A security test for network strength"]),
    ("What programming language did Guido van Rossum create?", "Python", ["Ruby", "Perl", "Java"]),
    ("What year was Google founded?", "1998", ["1995", "2000", "2002"]),
    ("What year was Apple founded?", "1976", ["1972", "1980", "1984"]),
    ("What year was Microsoft founded?", "1975", ["1970", "1980", "1984"]),
    ("What is Bitcoin?", "A decentralised digital cryptocurrency created by the pseudonymous Satoshi Nakamoto", ["A digital payment system by PayPal", "A government-backed digital currency", "A banking software platform"]),
    ("What is a 'blockchain'?", "A distributed ledger recording transactions in chronologically linked blocks", ["A type of encrypted hard drive", "A method of compressing data", "A cloud storage protocol"]),
    ("Who is credited with creating the first computer algorithm?", "Ada Lovelace (for Babbage's Analytical Engine)", ["Charles Babbage", "Grace Hopper", "Alan Turing"]),
    ("What was the first computer bug?", "A real moth found trapped in the Harvard Mark II relay in 1947", ["A logical error in the ENIAC code", "A wiring fault in the UNIVAC", "A software error in early IBM machines"]),
    ("What was MS-DOS?", "Microsoft Disk Operating System — Microsoft's early text-based operating system", ["A Microsoft database software", "A Microsoft spreadsheet program", "An IBM mainframe operating system"]),
    ("What year was Linux created, and by whom?", "1991, by Linus Torvalds", ["1989, by Richard Stallman", "1993, by Linus Torvalds", "1991, by Bill Joy"]),
    ("What does 'API' stand for?", "Application Programming Interface", ["Automated Program Instruction", "Application Protocol Integration", "Automated Processing Interface"]),
    ("What does 'DNS' stand for?", "Domain Name System — translates domain names into IP addresses", ["Dynamic Network Server", "Digital Naming Service", "Domain Navigation System"]),
    ("What is a 'VPN'?", "A Virtual Private Network that encrypts internet traffic for privacy and security", ["A Very Personal Network for home use", "A corporate wired intranet", "A Video Processing Node"]),
    ("What is 'two-factor authentication'?", "A security method requiring two forms of verification to access an account", ["A password manager feature", "Entering the same password twice", "A biometric login system"]),
    ("What is 'phishing'?", "A cyberattack using fake communications to trick users into revealing sensitive information", ["Installing malware via email attachments", "Hacking a website database", "Flooding a server with traffic"]),
    ("What is 'ransomware'?", "Malware that encrypts a victim's files and demands payment to restore access", ["Spyware that records keystrokes", "Adware displaying unwanted ads", "A worm that spreads across networks"]),
    ("What is a 'cookie' in web browsing?", "A small file stored by a website on your browser to remember your preferences or session", ["A type of malicious ad", "A cached image file", "A temporary download"]),
    ("What is 'the Internet of Things' (IoT)?", "The network of physical devices embedded with sensors connected to the internet", ["A peer-to-peer file sharing system", "A type of home Wi-Fi network", "An internet infrastructure protocol"]),
    ("What was ENIAC?", "One of the first general-purpose electronic computers, completed in 1945", ["The first commercial personal computer", "IBM's first mainframe", "The first transistor-based computer"]),
    ("What does 'debugging' mean?", "Finding and fixing errors or bugs in computer code", ["Cleaning a computer of viruses", "Optimising code for speed", "Updating software to a new version"]),
    ("What does 'cloud computing' mean?", "Delivering computing services — storage, processing, software — over the internet", ["Storing data on your local device", "A weather simulation system", "Using a supercomputer remotely via satellite"]),
    ("What is 'SaaS'?", "Software as a Service — software delivered and accessed via the internet on subscription", ["Software always available offline", "System-as-a-Server for enterprise", "Scheduled Automated Software"]),
    ("What is 'big data'?", "Extremely large datasets requiring specialised tools to process and analyse", ["Data encrypted with large keys", "The total volume of internet traffic", "A type of database software"]),
    ("What is a 'neural network' in AI?", "A computing system modelled loosely on the human brain's interconnected neurons", ["A physical network cable for high-speed computing", "A type of distributed server", "A chip architecture for gaming"]),
    ("What company created ChatGPT?", "OpenAI", ["Google", "Meta", "Microsoft"]),
    ("What is '5G'?", "The fifth generation of mobile network technology, offering higher speeds and lower latency than 4G", ["A 5-gigabyte data plan", "A type of Wi-Fi standard", "A satellite internet system"]),
    ("What was the 'Y2K bug'?", "A feared computing problem at year 2000 from storing years as two digits, risking date calculation errors", ["A virus released on 1 January 2000", "A power grid failure caused by software", "An internet outage in January 2000"]),
    ("What year was the first email sent?", "1971, by Ray Tomlinson", ["1965", "1975", "1969"]),
    ("Who invented the computer mouse?", "Doug Engelbart", ["Steve Jobs", "Bill Gates", "Alan Kay"]),
    ("What is 'Silicon Valley'?", "The technology hub in the San Francisco Bay Area, California, home to many major tech companies", ["A semiconductor manufacturing district in China", "A government research area in Texas", "An artificial intelligence campus in New York"]),
    ("What is 'Uber'?", "A ride-sharing platform connecting passengers with drivers via an app", ["A food delivery only service", "A logistics and shipping company", "A driverless car manufacturer"]),
    ("What is 'Airbnb'?", "An online marketplace for renting and booking short-term accommodation worldwide", ["A budget airline booking site", "A hotel management software", "A property sales platform"]),
    ("What is 'OCR'?", "Optical Character Recognition — converting images of text into machine-readable data", ["Open Content Repository", "Organised Cloud Resource", "Online Content Rating"]),
    ("What is 'LinkedIn'?", "A professional networking social platform for career development and business", ["A link-shortening service", "A Microsoft cloud storage product", "A customer review platform"]),
    ("What is a 'semiconductor'?", "A material with electrical conductivity between a conductor and insulator, used in electronic components", ["A device that conducts electricity at high temperatures only", "A type of battery material", "A glass used in LED displays"]),
    ("What is 'NVIDIA'?", "A US technology company that designs graphics processing units (GPUs) and AI chips", ["A Japanese electronics manufacturer", "A division of Intel", "A cloud computing subsidiary of Amazon"]),
    ("What is a 'GPU'?", "A Graphics Processing Unit — originally for rendering images, now also used for AI and scientific computing", ["A General Purpose Unit in server architecture", "A type of RAM chip", "A network processing card"]),
    ("What is a 'megabyte'?", "Approximately one million bytes of digital data", ["Exactly one thousand bytes", "Exactly one billion bytes", "Exactly one thousand kilobytes"]),
    ("What is 'data compression'?", "Reducing the size of data to save storage space or transmission bandwidth", ["Encrypting data for secure storage", "Organising data into folders", "Backing up data to multiple drives"]),
    ("What is 'SQL'?", "Structured Query Language — used to manage and query relational databases", ["Scripted Query Layering for APIs", "Secure Queue Link for networks", "Simple Queue Language for messaging"]),
    ("What is 'Ethernet'?", "A wired local area network technology using cables to connect devices", ["A wireless networking standard", "A type of internet protocol", "A cloud networking framework"]),
    ("What is 'object-oriented programming'?", "A programming paradigm organising code into objects containing data and methods", ["Programming using only mathematical functions", "Writing code without reusing any component", "A style of parallel programming"]),
    ("What is 'version control'?", "A system for tracking changes to code over time, enabling collaboration and rollback", ["A method of testing different software versions on users", "A patch management system", "Software for managing app store versions"]),
    ("What is 'GitHub'?", "A web-based platform for hosting code repositories and collaboration using Git", ["A version of Git by Microsoft", "An online coding competition platform", "A cloud storage service for developers"]),
    ("What is 'encryption'?", "The process of encoding data so only authorised parties with the key can read it", ["Compressing files for storage", "Hiding files in a folder", "Converting data to binary format"]),
    ("What is 'haptic feedback'?", "Technology producing vibrations to simulate the sense of touch on a device", ["A screen brightness adaptive technology", "A sound amplification system", "A fingerprint sensing method"]),
    ("What is 'DevOps'?", "A practice combining software development and IT operations to accelerate delivery", ["A type of software for managing servers", "A government IT department structure", "A project management methodology for designers"]),
    ("What is 'Docker'?", "A platform for building and running containerised applications", ["A file synchronisation tool", "A virtual machine manager", "A web server by Apache"]),
    ("What was 'the Y2K problem' caused by?", "Programs storing years as two-digit numbers (e.g., '99'), making '00' ambiguous", ["A software virus spreading on 1 January 2000", "Computers not being designed for leap years", "Network infrastructure overload on New Year's Day"]),
    ("What is 'Python' known for in AI and data science?", "A readable, versatile language with powerful libraries like NumPy, Pandas, and TensorFlow", ["Being the fastest language for AI tasks", "Having built-in AI capabilities without libraries", "Being used only for web development"]),
    ("What is 'JavaScript' used for in web development?", "Making web pages interactive and dynamic in the browser", ["Styling the visual appearance of web pages", "Structuring the content of web pages", "Hosting web servers"]),
    ("What is 'Java' known for?", "A platform-independent language — 'write once, run anywhere' — widely used in enterprise software", ["Being the language of the web front end", "Being the fastest programming language", "Being used exclusively for mobile apps"]),
    ("What is 'open-source' licensing (GPL)?", "The GNU General Public License requires any derivative software to also be open source", ["A licence allowing commercial use of open-source code without restriction", "A licence banning corporate use of open-source software", "A licence requiring payment for open-source software"]),
    ("What is 'the Internet Archive'?", "A digital library preserving websites, books, audio, and video online since 1996", ["A government backup of classified internet data", "Google's web history storage system", "A cybersecurity firm archiving malware samples"]),
    ("What year was Wikipedia launched?", "2001", ["1998", "2004", "2000"]),
    ("What is 'crowdfunding'?", "Raising money for a project by collecting small contributions from many people online", ["A government grant scheme for tech startups", "A type of venture capital investment", "A corporate bond issuance system"]),
    ("What is a 'chatbot'?", "An automated software program that simulates human conversation", ["A social media bot that auto-follows accounts", "A typing assistant that completes sentences", "An AI avatar for video calls"]),
    ("What is 'Pinterest'?", "A visual discovery and bookmarking social platform for ideas and images", ["A professional portfolio platform", "A video-only social platform", "A shopping comparison website"]),
    ("What is 'generative AI'?", "AI that creates new content — text, images, audio — based on patterns learned from training data", ["AI that generates system error reports", "AI that generates code automatically from flowcharts", "AI that replaces repetitive data entry tasks"]),
    ("Who co-founded Intel?", "Gordon Moore and Robert Noyce", ["Bill Gates and Paul Allen", "Steve Jobs and Steve Wozniak", "Larry Page and Sergey Brin"]),
    ("What is 'Ruby on Rails'?", "A web application framework written in the Ruby programming language", ["A database management tool", "A JavaScript front-end framework", "A Python-based web server"]),
    ("What is 'crowdsourcing'?", "Obtaining contributions of work, information, or funding from a large online community", ["Outsourcing IT work to overseas contractors", "Sharing computing resources across devices", "Collecting data through official surveys"]),
    ("What is 'agile software development'?", "An iterative approach to software development emphasising flexibility and collaboration over rigid planning", ["A method for writing code very quickly", "A project management tool for large teams", "A software testing methodology"]),
    ("What is a 'startup'?", "A newly established company, typically seeking rapid growth and innovation, often in technology", ["Any small business with fewer than 10 employees", "A company receiving government grants", "A company founded by students"]),
    ("What is 'digital transformation'?", "The process of integrating digital technology into all areas of a business, changing how it operates and delivers value", ["Digitising paper documents", "Moving a company's servers to the cloud", "Replacing all employees with AI"]),
    ("What is 'a/b testing' in software?", "Comparing two versions of a product or webpage to determine which performs better with users", ["Testing software on two operating systems", "Running parallel servers to prevent downtime", "A security audit comparing two code versions"]),
    ("What is 'the kernel' in an operating system?", "The core component that manages hardware resources, memory, and system calls", ["The graphical user interface layer", "The antivirus scanner built into the OS", "The program that launches at startup"]),
    ("What is 'XML'?", "Extensible Markup Language — a flexible language for storing and transporting structured data", ["A web styling language", "A scripting language for databases", "An image file format"]),
    ("What is 'JSON'?", "JavaScript Object Notation — a lightweight, human-readable data interchange format", ["A Java security protocol", "A type of relational database schema", "A network packet format"]),
    ("What is 'containerisation' in software?", "Packaging an application and its dependencies together to run consistently anywhere", ["Compressing software into archive files", "Separating front-end and back-end development", "Running multiple operating systems simultaneously"]),
    ("What is a 'database'?", "An organised, structured collection of data stored and accessed electronically", ["A backup drive for computer files", "A program for creating spreadsheets", "A programming language for data manipulation"]),
    ("What is 'Adobe Photoshop'?", "Professional image editing and manipulation software by Adobe", ["A free online photo filter app", "A 3D modelling program", "A vector illustration program"]),
    ("What is '3G' mobile technology?", "The third generation of mobile networks, enabling mobile internet browsing", ["A 3-gigabyte data plan", "The third version of GSM phones", "A type of Wi-Fi for mobile devices"]),
    ("What is 'the Internet Protocol (IP)'?", "The rules governing the format of data sent over the internet", ["A security certificate for websites", "A hardware standard for network cables", "A software licence for internet service providers"]),
    ("What year was the first commercial smartphone (IBM Simon) released?", "1994", ["1997", "1991", "2000"]),
    ("What is 'RSS'?", "Really Simple Syndication — a web feed format for delivering updated content automatically", ["Remote Server Synchronisation", "Read Stream Standard", "Real-time Sharing Service"]),
    ("What is 'Kubernetes'?", "An open-source system for automating deployment, scaling, and management of containerised applications", ["A type of database management system", "A cloud storage protocol", "A web application firewall"]),
    ("What is 'GitHub Copilot'?", "An AI-powered code completion tool developed by GitHub and OpenAI", ["A version control system for pilots", "A code review tool by Google", "A software licensing management system"]),
    ("What is 'Slack'?", "A messaging and collaboration platform for teams and workplaces", ["A social network for freelancers", "A project management app similar to Trello", "A video conferencing tool"]),
    ("What is the 'dark web'?", "Part of the internet accessible only through special software like Tor, not indexed by search engines", ["Websites that are turned off at night", "Illegal content on mainstream websites", "The unindexed content of private servers"]),
]

HARD: List[Tuple[str, str, List[str]]] = [
    ("What is a 'Turing machine'?", "A theoretical model of computation manipulating symbols on an infinite tape, formalising what is computable", ["A physical machine that passed the Turing Test in 1950", "A type of early electromechanical computer", "Alan Turing's original name for the ENIAC"]),
    ("What is the 'halting problem'?", "Turing's proof that no general algorithm can determine whether any given program will halt or run forever", ["The challenge of stopping a computer from crashing", "A benchmark for measuring CPU performance", "The problem of synchronising distributed systems"]),
    ("What is 'Big O notation'?", "A mathematical notation describing the worst-case time or space complexity of an algorithm", ["A binary operation count metric", "A benchmark for database query speed", "A measure of a network's maximum bandwidth"]),
    ("What is 'Dijkstra's algorithm'?", "An algorithm for finding the shortest paths from a source node to all nodes in a weighted graph", ["A sorting algorithm using divide and conquer", "A search algorithm for unweighted graphs", "A compression algorithm for network packets"]),
    ("What is the 'P vs NP problem'?", "The unsolved question of whether every problem whose solution can be quickly verified can also be quickly solved",["Whether processors can run polynomial programs","A question about network propagation speed","A problem about parallel vs non-parallel computing"],),("What is 'NP-completeness'?", "A class of problems where no known polynomial-time algorithm exists but solutions can be verified in polynomial time", ["Problems too complex for any computer to solve", "Problems solvable only by quantum computers", "Problems that require exponential memory"]),
    ("What is 'recursion' in programming?", "A function that calls itself with a simpler input to solve a problem by breaking it into sub-problems", ["A loop that iterates through an array", "A type of memory allocation method", "A technique for writing nested functions"]),
    ("What is 'garbage collection' in programming languages?", "Automatic memory management that identifies and frees memory no longer in use by the program", ["A tool for removing duplicate files", "A system for archiving old log files", "A security scan for malicious code"]),
    ("What is a 'race condition' in software?", "A bug where program outcome depends on the non-deterministic timing of concurrent operations", ["A performance issue on fast processors", "A network collision on shared channels", "A CPU overheating problem"]),
    ("What is 'deadlock' in computing?", "A state where two or more processes each wait for the other to release a resource, causing all to halt", ["When a CPU runs at 100% utilisation", "When a program crashes due to memory overflow", "When network packets arrive out of order"]),
    ("What is 'virtual memory'?", "A memory management technique using disk space to simulate additional RAM for running large programs", ["A type of RAM chip with no physical location", "Memory stored on remote servers", "A compression method for RAM data"]),
    ("What is the 'von Neumann architecture'?", "A design with a single shared memory for both program instructions and data, used in almost all modern computers", ["A dual-core processor design", "A network topology with a central hub", "A parallel computing architecture"]),
    ("What is 'quantum computing'?", "Computing using quantum mechanical phenomena (superposition, entanglement) to process information in fundamentally new ways", ["A type of computing using extremely cold processors", "Computing using multiple CPUs in parallel", "A computing method using light instead of electricity"]),
    ("What is 'superposition' in quantum computing?", "A qubit existing in multiple states (0 and 1) simultaneously until measured, enabling parallel computation", ["Multiple quantum computers running the same program", "A qubit's ability to change state instantly", "Running classical programs on quantum hardware"]),
    ("What is 'Shor's algorithm'?", "A quantum algorithm that factors large numbers exponentially faster than classical algorithms, threatening RSA encryption", ["A quantum search algorithm", "A quantum AI training method", "A classical algorithm for breaking symmetric encryption"]),
    ("What is 'RSA encryption'?", "A public-key cryptographic algorithm based on the computational difficulty of factoring large numbers", ["A symmetric key encryption standard", "A type of hash function", "A digital signature protocol based on elliptic curves"]),
    ("What is 'public-key cryptography'?", "An asymmetric encryption system using a public key to encrypt and a private key to decrypt", ["Encryption where the same key encrypts and decrypts", "A key-sharing protocol for private networks", "A cryptographic method using three keys"]),
    ("What is 'SSL/TLS'?", "Cryptographic protocols securing internet communications, underlying HTTPS", ["A type of Wi-Fi security standard", "A hardware chip for secure storage", "An API authentication standard"]),
    ("What is a 'SQL injection attack'?", "Inserting malicious SQL code into input fields to manipulate or dump a database", ["A denial-of-service attack on a SQL server", "A brute force attack on database passwords", "Encrypting a database to demand ransom"]),
    ("What is 'cross-site scripting' (XSS)?", "Injecting malicious scripts into web pages viewed by other users to steal data or hijack sessions", ["Embedding malware in downloaded files", "Forging requests from a user's browser to a server", "Flooding a web server with requests"]),
    ("What is a 'zero-day exploit'?", "An attack exploiting a software vulnerability unknown to the vendor, for which no patch exists", ["An attack on the first day after a software release", "A vulnerability that only works once", "A brute force attack taking zero days to prepare"]),
    ("What is 'GDPR'?", "The General Data Protection Regulation — the EU law governing personal data collection and use", ["The Global Data Privacy Rule", "The German Data Protection Register", "The General Digital Privacy Rights Act"]),
    ("What is 'the Tor network'?", "An anonymity network routing traffic through multiple volunteer relays to conceal the user's identity", ["A dark web hosting platform", "A peer-to-peer file sharing network", "A government surveillance network"]),
    ("What is 'Ethereum'?", "A decentralised blockchain platform supporting smart contracts and decentralised applications", ["A Bitcoin fork with faster transactions", "A cryptocurrency exchange platform", "A stable coin pegged to the Euro"]),
    ("What is a 'smart contract'?", "Self-executing code on a blockchain that automatically enforces agreement terms without an intermediary", ["A legally binding digital contract", "An AI that negotiates contracts", "A PDF signed with a digital signature"]),
    ("What is 'proof of work' in blockchain?", "A consensus mechanism requiring nodes to solve computationally intensive puzzles to add blocks to the chain", ["Validators proving they own currency to confirm blocks", "A digital audit trail proving transactions occurred", "A system where humans verify blockchain entries"]),
    ("What is a 'convolutional neural network' (CNN)?", "A neural network architecture using convolution layers especially effective for image recognition", ["A network that processes natural language", "A neural network that uses recurrent connections", "A network for time series prediction"]),
    ("What is 'natural language processing' (NLP)?", "A field of AI enabling computers to understand, interpret, and generate human language", ["AI that reads handwritten text", "Speech-to-text conversion only", "A method of compressing text data"]),
    ("What is the 'transformer architecture' in AI?", "A neural network design using self-attention mechanisms that processes input in parallel, foundational to LLMs", ["A type of GPU specifically for AI training", "A method for converting neural networks between frameworks", "A hardware design for fast matrix multiplication"]),
    ("What does 'GPT' stand for?", "Generative Pre-trained Transformer", ["General Purpose Technology", "Generalised Pattern Tokeniser", "Gradient Prediction Tool"]),
    ("What is 'gradient descent'?", "An optimisation algorithm that iteratively adjusts model parameters in the direction that minimises a loss function", ["A method of reducing redundant data in training sets", "A technique for removing outliers from datasets", "An algorithm for sorting training examples"]),
    ("What is 'overfitting' in machine learning?", "When a model learns training data so precisely it performs poorly on new, unseen data", ["When a model takes too long to train", "When a model has too many layers", "When training data is insufficient"]),
    ("What is 'backpropagation'?", "The algorithm computing gradients of the loss function with respect to each weight by propagating error backward through the network", ["A method of reversing incorrect training data", "An algorithm for rechecking outputs against inputs", "A way of reversing overfitting"]),
    ("What is 'reinforcement learning'?", "A machine learning approach where an agent learns optimal behaviour by receiving rewards and penalties for actions", ["Training a model on labelled examples", "Learning from unlabelled data", "A method of distilling knowledge from a large model"]),
    ("What did 'AlphaGo' achieve in 2016?", "It defeated world Go champion Lee Sedol — the first AI to beat a professional Go player", ["It defeated the world chess champion", "It solved protein folding", "It passed the Turing Test"]),
    ("What is 'Amdahl's Law'?", "A formula stating that the maximum speedup from parallelism is limited by the sequential fraction of the task", ["A law governing processor clock speed limits", "A rule about network bandwidth scaling", "A principle about memory access speed"]),
    ("What is 'the OSI model'?", "A seven-layer conceptual framework dividing network communication into separate abstraction layers", ["A physical cable standard for networks", "A security protocol for the internet", "An internet address assignment system"]),
    ("What is 'the TCP Three-Way Handshake'?", "The SYN, SYN-ACK, ACK sequence establishing a reliable TCP connection before data transfer", ["A method of encrypting data in three steps", "A packet routing protocol for internet traffic", "A load balancing algorithm"]),
    ("What is 'RAID'?", "Redundant Array of Independent Disks — combining multiple disks for redundancy and/or performance", ["Random Access Interface Device", "Remote Archive and Index Database", "Read-Accelerated Input Drive"]),
    ("What is the 'CAP theorem'?", "A distributed systems theorem stating a system can guarantee only two of: Consistency, Availability, Partition tolerance", ["A theorem about maximum CPU cache size", "A rule about API rate limiting", "A formula for network packet loss"]),
    ("What is 'MapReduce'?", "A programming model for processing large datasets in parallel across a distributed cluster", ["A JavaScript function combining map and filter", "A database query optimisation technique", "An algorithm for compressing map data"]),
    ("What is 'Apache Kafka'?", "A distributed event streaming platform for high-throughput, fault-tolerant real-time data pipelines", ["An open-source SQL database", "A web server by the Apache Software Foundation", "A machine learning library"]),
    ("What is 'the SOLID principles'?", "Five object-oriented design principles: Single responsibility, Open-closed, Liskov substitution, Interface segregation, Dependency inversion", ["A set of security standards for APIs", "A database normalisation framework", "Principles for functional programming"]),
    ("What is 'technical debt'?", "The implied future cost of rework caused by choosing a quick, imperfect solution in the present", ["Actual money owed for software licences", "The cost of maintaining legacy systems", "The expense of hiring technical staff"]),
    ("What is 'Conway's Law'?", "The principle that software architectures tend to mirror the communication structures of the organisations that build them", ["A rule that programming languages evolve in five-year cycles", "A theorem about compiler optimisation", "A law governing open source contribution rates"]),
    ("What is 'the Church-Turing thesis'?", "The hypothesis that any effectively calculable function can be computed by a Turing machine", ["A theorem proving that computers are deterministic", "A proof that quantum computers outperform classical ones", "A conjecture about the speed of algorithms"]),
    ("What is 'entropy' in information theory?", "Shannon's measure of the average uncertainty or information content in a message", ["A measure of a system's disorder in thermodynamics only", "The rate at which data degrades in storage", "The amount of redundancy in a compressed file"]),
    ("What is 'Huffman coding'?", "A lossless compression algorithm assigning shorter codes to more frequent symbols", ["A run-length encoding scheme", "A lossy compression method for images", "An error correction code for network transmission"]),
    ("What is 'JPEG compression'?", "A lossy image compression method using the discrete cosine transform to reduce file size", ["A lossless compression method for images", "A vector graphics compression standard", "A compression format for video files"]),
    ("What is a 'content delivery network' (CDN)?", "A distributed network of servers delivering web content from the server closest to the user", ["A type of internet service provider", "A firewall for web applications", "A cloud database replication system"]),
    ("What was 'ENIAC' and why was it significant?", "The Electronic Numerical Integrator and Computer (1945) — one of the first general-purpose electronic computers, used for artillery calculations", ["The first personal computer, used for home tasks in 1945", "IBM's first mainframe designed for banking", "The first computer to use transistors"]),
    ("What is 'deep learning'?", "A subset of machine learning using neural networks with many layers to learn hierarchical representations from raw data", ["Machine learning using only linear models", "AI that learns from human demonstrations only", "A method of training AI on structured data"]),
    ("What is 'transfer learning'?", "Reusing a model pre-trained on a large dataset to solve a related problem with less data", ["Copying code from one machine learning model to another", "Moving a trained model to a faster computer", "Sharing model weights between competing companies"]),
    ("What is the 'No Free Lunch theorem' in machine learning?", "The principle that no single algorithm performs best across all possible problems", ["A theorem proving neural networks always outperform simpler models", "A rule that all models require labelled data", "A proof that training always improves a model"]),
    ("What is 'regularisation' in machine learning?", "Techniques that prevent overfitting by adding a penalty for model complexity during training", ["Methods to speed up model training", "Techniques for increasing dataset size", "Processes for normalising input features"]),
    ("What is 'k-fold cross-validation'?", "A model evaluation technique dividing data into k subsets and training k times, using each subset as the test set once", ["Running a model k times and averaging results", "Splitting data into training and test sets once, k times", "Validating model outputs against k expert reviewers"]),
    ("What is 'lambda calculus'?", "A formal system for expressing computation through function abstraction and application, foundational to functional programming", ["A calculus extension for computing derivatives", "A matrix operation used in deep learning", "A statistical method for Bayesian inference"]),
    ("What is 'the von Neumann bottleneck'?", "The performance limitation caused by transferring data between the CPU and memory over a single bus", ["The limit on how many cores a CPU can have", "The maximum clock speed of a von Neumann processor", "The memory limitation of early vacuum tube computers"]),
    ("What is 'branch prediction' in CPUs?", "A technique where the processor guesses the outcome of conditional branches to keep the pipeline filled", ["Predicting which code branch will have bugs", "A compiler optimisation to reduce code branches", "Selecting the fastest code path at compile time"]),
    ("What is 'speculative execution'?", "Performing work before it is known to be needed, to keep the CPU pipeline busy and improve performance", ["Running code that might not be needed later", "A security technique for isolating processes", "Running the same code on multiple cores simultaneously"]),
    ("What security vulnerability did Meltdown and Spectre expose?", "Flaws in speculative execution allowing malicious programs to read privileged memory from other processes", ["Buffer overflow vulnerabilities in modern browsers", "A weakness in AES encryption algorithms", "A flaw in Wi-Fi WPA2 authentication"]),
    ("What is a 'hash collision'?", "When two different inputs produce the same output from a hash function", ["When a hash function is too slow for real-time use", "When a password is stored in plaintext", "When a hash table runs out of memory"]),
    ("What is 'bcrypt'?", "A password hashing function designed to be computationally expensive to resist brute-force attacks", ["A type of symmetric encryption", "An asymmetric encryption standard", "A lossless file compression algorithm"]),
    ("What is 'the Merkle tree'?", "A data structure where each leaf node is a hash of data, and each non-leaf is a hash of its children — used in blockchain and version control", ["A binary search tree optimised for sorted data", "A tree structure for organising file systems", "A type of decision tree in machine learning"]),
    ("What is 'eventual consistency'?", "A distributed systems model where replicas will converge to the same state given enough time and no new updates", ["Guaranteeing all reads see the most recent write", "A model requiring human review before data is committed", "A consistency model for single-node databases only"]),
    ("What is 'the Byzantine Generals Problem'?", "A distributed computing problem about achieving consensus among nodes when some may send false information", ["A historical problem about Roman encryption", "A distributed database synchronisation failure", "A networking problem about packet routing"]),
    ("What is 'side-channel attack'?", "An attack exploiting physical information from a system (timing, power, electromagnetic emissions) rather than the algorithm itself", ["An attack through a system's management interface", "Exploiting vulnerabilities in third-party libraries", "Gaining access via social engineering"]),
    ("What is 'model distillation' in AI?", "Training a smaller model to mimic the behaviour of a larger model, producing a compact but capable system", ["Removing irrelevant features from training data", "Compressing a model's file size for deployment", "Summarising a model's decision making into rules"]),
    ("What is 'attention mechanism' in transformers?", "A technique allowing the model to weight the importance of different parts of the input when generating each output token", ["A system highlighting important words for human reviewers", "A memory module storing key-value pairs", "A gating mechanism controlling information flow between layers"]),
    ("What is 'federated learning'?", "A machine learning approach training models on distributed local data without centralising it on a server", ["Learning from multiple datasets by combining them", "Using multiple models trained independently", "Training a model in multiple countries for global datasets"]),
    ("What is 'differential privacy'?", "A mathematical framework for ensuring that individual records in a dataset cannot be identified from aggregate statistics", ["Encrypting individual records before sharing", "Removing all personal data from a dataset", "Using different privacy laws in different jurisdictions"]),
    ("What is the 'Raft consensus algorithm'?", "A protocol for achieving fault-tolerant consensus in a distributed system through leader election and log replication", ["A routing protocol for distributed networks", "A consensus algorithm for blockchain mining", "A protocol for database transaction management"]),
    ("What is 'WebAssembly' (WASM)?", "A binary instruction format enabling high-performance code (written in languages like C++) to run in web browsers", ["A new version of JavaScript", "A web framework for building APIs", "An HTML extension for visual components"]),
    ("What is 'GraphQL'?", "A query language for APIs allowing clients to request exactly the data they need", ["A graph database query language", "A type of REST API standard", "A NoSQL database interface"]),
    ("What is 'immutable infrastructure'?", "An approach where infrastructure components are replaced rather than modified after deployment", ["Infrastructure that cannot be shut down", "A server configuration that never changes its hardware", "Redundant systems that mirror each other"]),
    ("What is the 'actor model' in concurrent programming?", "A mathematical model treating actors as the fundamental unit of concurrent computation, communicating only through messages", ["A design pattern for building user interfaces", "A threading model using shared memory", "A parallel processing model using GPU cores"]),
    ("What is 'time complexity' of an algorithm?", "A function describing how the number of operations grows relative to input size", ["The actual time taken to run the algorithm", "The memory used per second of runtime", "The number of lines of code in the algorithm"]),
    ("What is a 'memory leak'?", "A bug where a program allocates memory but fails to release it when done, gradually consuming available memory", ["A hardware fault causing data corruption in RAM", "A security vulnerability allowing memory to be read remotely", "An error in virtual memory configuration"]),
    ("What is 'tail call optimisation'?", "A compiler optimisation that eliminates the stack frame for tail calls, enabling recursive functions to run in constant stack space", ["Optimising the last function in a program", "Removing dead code at the end of functions", "Caching the results of the last function call"]),
    ("What is 'the semantic web'?", "Tim Berners-Lee's vision of a web where machines can interpret the meaning of content through structured data", ["A web designed for natural language search only", "The next version of the World Wide Web (Web 3.0)", "A network of AI-connected websites"]),
    ("What is 'zero-knowledge proof'?", "A cryptographic method where one party proves to another that a statement is true without revealing any information beyond the proof itself", ["A security protocol requiring no passwords", "Proving software works correctly without testing", "An encryption method with no key"]),
    ("What is 'homomorphic encryption'?", "Encryption allowing computation on ciphertext, producing an encrypted result that, when decrypted, matches the result of operations on plaintext", ["Encryption that uses the same key for encryption and decryption", "A form of symmetric encryption for cloud data", "An encryption scheme requiring no key management"]),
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
                "hint": f"{level.capitalize()} technology question.",
                "active": True, "createdBy": "seed_technology_quizzes.py",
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
    print(f"Prepared {len(questions)} technology questions.")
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
        print(f"Wiped {deleted} existing technology questions.")
    batch = db.batch()
    for q in questions:
        doc_id = f"{q['difficulty']}_{q['order']:03d}_{slug(q['text'])[:36]}"
        batch.set(q_ref.document(doc_id), q)
    batch.commit()
    print(f"Wrote {len(questions)} technology questions to Categories/{CATEGORY_ID}/Questions.")

if __name__ == "__main__":
    main()
