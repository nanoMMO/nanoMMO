# Flyway with the migrations inside, for machines without the repository.
FROM flyway/flyway:13.15.0
COPY *.sql /flyway/migrations/
ENV FLYWAY_LOCATIONS=filesystem:/flyway/migrations \
    FLYWAY_VALIDATE_MIGRATION_NAMING=true
CMD ["migrate"]
