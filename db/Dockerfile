# The migrations in an image, for a machine that runs a release's images
# without the repository, built from this folder as docker build db. It's
# Flyway with them inside, and migrates the database FLYWAY_URL names.
FROM flyway/flyway:13.13.0
COPY *.sql /flyway/migrations/
ENV FLYWAY_LOCATIONS=filesystem:/flyway/migrations \
    FLYWAY_VALIDATE_MIGRATION_NAMING=true
CMD ["migrate"]
