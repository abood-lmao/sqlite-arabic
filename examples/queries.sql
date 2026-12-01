.load ./build/arabic
CREATE VIRTUAL TABLE quran USING fts5(body, tokenize = 'arabic');
INSERT INTO quran(body) VALUES
  ('بِسْمِ ٱللَّهِ ٱلرَّحْمَٰنِ ٱلرَّحِيمِ'),
  ('ٱلْحَمْدُ لِلَّهِ رَبِّ ٱلْعَٰلَمِينَ'),
  ('ٱلرَّحْمَٰنِ ٱلرَّحِيمِ');

SELECT rowid FROM quran WHERE quran MATCH 'الرحيم';
SELECT rowid FROM quran WHERE quran MATCH '"الرحمن الرحيم"';
SELECT rowid FROM quran WHERE quran MATCH 'NEAR(بسم الرحيم, 2)';
SELECT rowid FROM quran WHERE quran MATCH 'الحم*';
SELECT highlight(quran, 0, '[', ']') FROM quran WHERE quran MATCH 'الرحمن' AND rowid = 1;
SELECT snippet(quran, 0, '[', ']', '...', 2) FROM quran WHERE quran MATCH 'رب';

CREATE VIRTUAL TABLE news USING fts5(body, tokenize = 'arabic stem light');
INSERT INTO news(body) VALUES ('يعمل المدرسون في المدرسة');
SELECT count(*) FROM news WHERE news MATCH 'مدرسة';

SELECT arabic_normalize('إلى المدرسة');
SELECT arabic_normalize('إلى المدرسة', 'teh 0 alef_maksura 0');
SELECT arabic_tokens('كِتاب');
SELECT token, start, end_offset FROM arabic_tokens('قال: «مرحبا»، وMicrosoft');
SELECT token FROM arabic_tokens('والمدرسون', 'stem light');
