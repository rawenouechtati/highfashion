-- =====================================================================
--  CONTROLE D'ACCES PAR CODE : preparation de la base (Oracle 11g, utilisateur SMARTSTITCH)
--  Le module Clients ajoute deja la colonne CODE_ACCES tout seul ; ce script sert si l'utilisateur
--  Oracle n'a pas le droit ALTER TABLE, ou pour preparer des codes de test.
-- =====================================================================

-- 1. Colonne du code d'acces (a executer une seule fois ; erreur ORA-01430 = la colonne existe deja)
ALTER TABLE client ADD (code_acces VARCHAR2(8));

-- 2. Voir les codes existants (ce sont les codes a taper sur le clavier de l'Arduino)
SELECT id, prenom, nom, code_acces FROM client ORDER BY nom;

-- 3. Donner un code connu a un client pour la demonstration (remplacer le code et l'id)
-- UPDATE client SET code_acces = '1234' WHERE id = 5;
-- COMMIT;

-- 4. Verifier si un code existe (c'est la requete faite par l'application)
-- SELECT prenom FROM client WHERE code_acces = '1234';
